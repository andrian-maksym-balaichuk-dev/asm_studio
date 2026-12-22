#include <asmstudio/emit/NativeEmitter.h>

#include <asmstudio/ir/Liveness.h>
#include <asmstudio/support/Overloaded.h>

#include <algorithm>
#include <format>
#include <optional>
#include <set>
#include <span>
#include <string_view>

namespace asmstudio
{
	namespace
	{
		constexpr std::size_t MemoryWords{ 1'024 };
		constexpr std::size_t StackWords{ 1'024 };
		constexpr std::size_t MaxCallDepth{ 1'024 };
		constexpr std::size_t WordBytes{ 8 };

		// Registers the allocator may hand out; the rest hold operands, counters and addresses.
		constexpr std::array<std::string_view, 18> Arm64Registers{ "x4",  "x5",  "x6",  "x7",  "x8",  "x9",
			                                                       "x10", "x11", "x12", "x13", "x14", "x15",
			                                                       "x19", "x20", "x21", "x22", "x23", "x24" };
		constexpr std::array<std::string_view, 8> X86Registers{ "rbx", "rsi", "rdi", "r8", "r9", "r10", "r12", "r13" };

		struct Allocation
		{
			std::vector<std::optional<std::string>> place; /**< per value; empty for values the code never touches */
			std::vector<std::size_t> conflicts;
			std::vector<std::optional<std::size_t>> slot; /**< set for spilled values */
			std::size_t slots{};
		};

		[[nodiscard]] Allocation Allocate(const ir::Function& function, const std::span<const std::string_view> registers)
		{
			const std::size_t count{ function.values.size() };
			std::vector<std::set<std::size_t>> interferes(count);
			std::vector<bool> used(count, false);
			const auto liveOut{ ir::LiveOut(function) };

			for (std::size_t block{ 0 }; block < function.blocks.size(); ++block)
			{
				ir::ValueSet live{ liveOut[block] };
				const auto& instrs{ function.blocks[block].instrs };
				for (auto instr{ instrs.rbegin() }; instr != instrs.rend(); ++instr)
				{
					for (const ValueId input : instr->inputs) { used[input.value] = true; }
					if (const auto output{ instr->output })
					{
						used[output->value] = true;
						// Writing a value destroys whatever else is still needed in the same place.
						for (std::size_t other{ 0 }; other < count; ++other)
						{
							if (live[other] && (other != output->value))
							{
								interferes[output->value].insert(other);
								interferes[other].insert(output->value);
							}
						}
					}
					ir::StepBackward(*instr, live);
				}
			}

			Allocation allocation{ .place = std::vector<std::optional<std::string>>(count),
				                   .conflicts = std::vector<std::size_t>(count),
				                   .slot = std::vector<std::optional<std::size_t>>(count) };

			// The most constrained values choose first.
			std::vector<std::size_t> order{};
			for (std::size_t value{ 0 }; value < count; ++value)
			{
				allocation.conflicts[value] = interferes[value].size();
				if (used[value])
				{
					order.push_back(value);
				}
			}
			std::ranges::stable_sort(order, std::ranges::greater{}, [&interferes](const std::size_t value) {
				return interferes[value].size();
			});

			for (const std::size_t value : order)
			{
				std::set<std::string_view> taken{};
				for (const std::size_t other : interferes[value])
				{
					if (const auto& place{ allocation.place[other] })
					{
						taken.insert(*place);
					}
				}
				const auto free{ std::ranges::find_if(registers, [&taken](const std::string_view name) {
					return !taken.contains(name);
				}) };
				if (free != registers.end())
				{
					allocation.place[value] = std::string{ *free };
				}
				else
				{
					// shortcut: every spilled value gets its own slot; share slots when frames grow too large.
					const std::size_t slot{ allocation.slots++ };
					allocation.slot[value] = slot;
					allocation.place[value] = std::format("spill {}", slot);
				}
			}
			return allocation;
		}

		[[nodiscard]] std::uint64_t Bits(const ir::Constant& constant) noexcept
		{
			return std::visit(
			    Overloaded{
			        [](const bool value) -> std::uint64_t { return value ? 1U : 0U; },
			        [](const std::int64_t value) -> std::uint64_t { return static_cast<std::uint64_t>(value); },
			        [](const std::uint64_t value) -> std::uint64_t { return value; },
			        [](const double value) -> std::uint64_t {
				        return static_cast<std::uint64_t>(static_cast<std::int64_t>(value));
			        },
			    },
			    constant);
		}

		/**
		 * Writes one function. Every operation loads its operands into the scratch registers A and B,
		 * works there and stores the result, so only the small per-operation text differs between processors.
		 */
		class Writer
		{
		public:
			Writer(const ir::Function& function, const NativeArch arch)
			: m_function{ function }, m_arm{ arch == NativeArch::Arm64 }, m_allocation{
				  Allocate(function, m_arm ? std::span<const std::string_view>{ Arm64Registers } : std::span<const std::string_view>{ X86Registers })
			  }
			{}

			[[nodiscard]] NativeListing Run()
			{
				Prologue();
				for (const ir::Block& block : m_function.blocks)
				{
					Label(std::format("L_blk_{}", block.id.value));
					for (const ir::Instr& instr : block.instrs) { Instruction(instr); }
					// A block without a terminator returns.
					if (block.instrs.empty() || !block.instrs.back().IsTerminator())
					{
						Return(std::nullopt);
					}
				}
				Epilogue();

				NativeListing listing{ .assembly = std::move(m_text), .locations = {} };
				for (std::size_t value{ 0 }; value < m_function.values.size(); ++value)
				{
					if (const auto& place{ m_allocation.place[value] })
					{
						const std::string& name{ m_function.values[value].name };
						listing.locations.push_back(
						    { ValueId{ static_cast<std::uint32_t>(value) },
						      name.empty() ? std::format("v{}", value) : name, *place, m_allocation.conflicts[value] });
					}
				}
				return listing;
			}

		private:
			enum class Scratch : std::uint8_t
			{
				A,
				B,
			};

			[[nodiscard]] std::string_view Reg(const Scratch scratch) const noexcept
			{
				if (m_arm)
				{
					return (scratch == Scratch::A) ? "x0" : "x1";
				}
				return (scratch == Scratch::A) ? "rax" : "rcx";
			}

			template <typename... Arguments>
			void Line(std::format_string<Arguments...> format, Arguments&&... arguments)
			{
				m_text += "    ";
				m_text += std::format(format, std::forward<Arguments>(arguments)...);
				m_text += '\n';
			}

			void Label(const std::string_view name)
			{
				m_text += name;
				m_text += ":\n";
			}

			// The frame holds, from its base: spill slots, the saved result pointer, memory, then the value stack.
			[[nodiscard]] std::size_t ResultOffset() const noexcept
			{
				return m_allocation.slots * WordBytes;
			}
			[[nodiscard]] std::size_t MemoryOffset() const noexcept
			{
				return ResultOffset() + WordBytes;
			}
			[[nodiscard]] std::size_t StackOffset() const noexcept
			{
				return MemoryOffset() + (MemoryWords * WordBytes);
			}
			[[nodiscard]] std::size_t FrameBytes() const noexcept
			{
				const std::size_t bytes{ StackOffset() + (StackWords * WordBytes) };
				return (bytes + 15U) & ~std::size_t{ 15 };
			}

			void Immediate(const std::string_view reg, const std::uint64_t value)
			{
				if (!m_arm)
				{
					Line("movabs {}, {}", reg, static_cast<std::int64_t>(value));
					return;
				}
				// ARM64 builds a constant 16 bits at a time.
				Line("movz {}, #{}", reg, value & 0xFFFFU);
				for (unsigned shift{ 16 }; shift < 64; shift += 16)
				{
					if (const auto part{ (value >> shift) & 0xFFFFU })
					{
						Line("movk {}, #{}, lsl #{}", reg, part, shift);
					}
				}
			}

			void Move(const std::string_view to, const std::string_view from)
			{
				Line("mov {}, {}", to, from);
			}

			void LoadFrame(const std::string_view reg, const std::size_t offset)
			{
				if (m_arm)
				{
					Line("ldr {}, [x29, #{}]", reg, offset);
				}
				else
				{
					Line("mov {}, qword ptr [rbp + {}]", reg, offset);
				}
			}

			void StoreFrame(const std::string_view reg, const std::size_t offset)
			{
				if (m_arm)
				{
					Line("str {}, [x29, #{}]", reg, offset);
				}
				else
				{
					Line("mov qword ptr [rbp + {}], {}", offset, reg);
				}
			}

			void Read(const ValueId value, const Scratch into)
			{
				if (const auto slot{ m_allocation.slot[value.value] })
				{
					LoadFrame(Reg(into), *slot * WordBytes);
				}
				else if (const auto& place{ m_allocation.place[value.value] })
				{
					Move(Reg(into), *place);
				}
			}

			void Write(const ValueId value, const Scratch from)
			{
				if (const auto slot{ m_allocation.slot[value.value] })
				{
					StoreFrame(Reg(from), *slot * WordBytes);
				}
				else if (const auto& place{ m_allocation.place[value.value] })
				{
					Move(*place, Reg(from));
				}
			}

			void JumpTo(const std::string_view label)
			{
				Line("{} {}", m_arm ? "b" : "jmp", label);
			}

			void JumpIfZero(const Scratch scratch, const std::string_view label)
			{
				if (m_arm)
				{
					Line("cbz {}, {}", Reg(scratch), label);
					return;
				}
				Line("test {0}, {0}", Reg(scratch));
				Line("jz {}", label);
			}

			// Jumps when the unsigned value of the register is at least the limit.
			void JumpIfAtLeast(const std::string_view reg, const std::size_t limit, const std::string_view label)
			{
				if (m_arm)
				{
					Line("cmp {}, #{}", reg, limit);
					Line("b.hs {}", label);
					return;
				}
				Line("cmp {}, {}", reg, limit);
				Line("jae {}", label);
			}

			void Add(const std::string_view reg, const int amount)
			{
				if (m_arm)
				{
					Line("{0} {1}, {1}, #{2}", (amount < 0) ? "sub" : "add", reg, std::abs(amount));
				}
				else
				{
					Line("{} {}, {}", (amount < 0) ? "sub" : "add", reg, std::abs(amount));
				}
			}

			[[nodiscard]] std::string_view Count() const noexcept
			{
				return m_arm ? "x26" : "r14";
			}
			[[nodiscard]] std::string_view Depth() const noexcept
			{
				return m_arm ? "x27" : "r15";
			}

			// Moves a word between scratch B and the frame array at offset, indexed by a register.
			void Indexed(const bool store, const std::size_t offset, const std::string_view index)
			{
				if (m_arm)
				{
					Immediate("x16", offset);
					Line("add x16, x29, x16");
					Line("{} x1, [x16, {}, lsl #3]", store ? "str" : "ldr", index);
				}
				else if (store)
				{
					Line("mov qword ptr [rbp + {}*8 + {}], rcx", index, offset);
				}
				else
				{
					Line("mov rcx, qword ptr [rbp + {}*8 + {}]", index, offset);
				}
			}

			void Prologue()
			{
				m_text += m_arm ? "// ARM64, int asmstudio_run(int64_t* result)\n" :
				                  "// x86-64, int asmstudio_run(int64_t* result)\n.intel_syntax noprefix\n";
				m_text += ".text\n.p2align 2\n.globl asmstudio_run\n.globl _asmstudio_run\n";
				Label("asmstudio_run");
				Label("_asmstudio_run");
				if (m_arm)
				{
					Line("stp x29, x30, [sp, #-96]!");
					Line("stp x19, x20, [sp, #16]");
					Line("stp x21, x22, [sp, #32]");
					Line("stp x23, x24, [sp, #48]");
					Line("stp x26, x27, [sp, #64]");
					Immediate("x16", FrameBytes());
					Line("sub sp, sp, x16");
					Line("mov x29, sp");
					StoreFrame("x0", ResultOffset());
				}
				else
				{
					for (const std::string_view reg : { "rbp", "rbx", "r12", "r13", "r14", "r15" })
					{
						Line("push {}", reg);
					}
					Line("sub rsp, {}", FrameBytes());
					Line("mov rbp, rsp");
					StoreFrame("rdi", ResultOffset());
				}

				// Memory, spill slots and registers start at zero.
				Immediate(Reg(Scratch::A), 0);
				for (std::size_t slot{ 0 }; slot < m_allocation.slots; ++slot)
				{
					StoreFrame(Reg(Scratch::A), slot * WordBytes);
				}
				Immediate(Reg(Scratch::B), 0);
				Immediate(Depth(), 0);
				Label("L_clear");
				Indexed(true, MemoryOffset(), Depth());
				Add(Depth(), 1);
				if (m_arm)
				{
					Line("cmp x27, #{}", MemoryWords);
					Line("b.lo L_clear");
				}
				else
				{
					Line("cmp r15, {}", MemoryWords);
					Line("jb L_clear");
				}
				Immediate(Depth(), 0);
				Immediate(Count(), 0);
				for (const auto& place : m_allocation.place)
				{
					if (place && !place->starts_with("spill"))
					{
						Immediate(*place, 0);
					}
				}
			}

			void Return(const std::optional<ValueId> value)
			{
				const std::string inner{ std::format("L_return_{}", m_returns++) };
				// Inside a call, go back to it; otherwise hand the value to the caller of asmstudio_run.
				if (m_hasCalls)
				{
					Move(Reg(Scratch::A), Depth());
					JumpIfZero(Scratch::A, inner);
					Add(Depth(), -1);
					Line("ret");
					Label(inner);
				}
				if (value)
				{
					Read(*value, Scratch::B);
				}
				else
				{
					Immediate(Reg(Scratch::B), 0);
				}
				LoadFrame(Reg(Scratch::A), ResultOffset());
				if (m_arm)
				{
					Line("str x1, [x0]");
					Line("mov w0, #0");
				}
				else
				{
					Line("mov qword ptr [rax], rcx");
					Line("xor eax, eax");
				}
				JumpTo("L_exit");
			}

			void Epilogue()
			{
				constexpr std::array<std::string_view, 4> Errors{ "L_divide", "L_empty", "L_address", "L_overflow" };
				for (std::size_t error{ 0 }; error < Errors.size(); ++error)
				{
					Label(Errors[error]);
					Line("mov {}, {}{}", m_arm ? "w0" : "eax", m_arm ? "#" : "", error + 1);
					JumpTo("L_exit");
				}
				Label("L_exit");
				if (m_arm)
				{
					Immediate("x16", FrameBytes());
					Line("add sp, x29, x16");
					Line("ldp x19, x20, [sp, #16]");
					Line("ldp x21, x22, [sp, #32]");
					Line("ldp x23, x24, [sp, #48]");
					Line("ldp x26, x27, [sp, #64]");
					Line("ldp x29, x30, [sp], #96");
				}
				else
				{
					// rbp is the frame base, so this also drops the return addresses of unfinished calls.
					Line("lea rsp, [rbp + {}]", FrameBytes());
					for (const std::string_view reg : { "r15", "r14", "r13", "r12", "rbx", "rbp" })
					{
						Line("pop {}", reg);
					}
				}
				Line("ret");
			}

			void Divide(const ir::Instr& instr)
			{
				const bool remainder{ instr.op == ir::Op::Mod };
				Read(instr.inputs[0], Scratch::A);
				Read(instr.inputs[1], Scratch::B);
				JumpIfZero(Scratch::B, "L_divide");
				if (m_arm)
				{
					// sdiv already wraps INT64_MIN / -1.
					Line("sdiv x2, x0, x1");
					Line("{}", remainder ? "msub x0, x2, x1, x0" : "mov x0, x2");
					return;
				}
				// idiv faults on INT64_MIN / -1, so -1 is handled apart.
				const std::size_t number{ m_labels++ };
				Line("cmp rcx, -1");
				Line("jne L_idiv_{}", number);
				Line("{}", remainder ? "xor eax, eax" : "neg rax");
				JumpTo(std::format("L_divided_{}", number));
				Label(std::format("L_idiv_{}", number));
				Line("cqo");
				Line("idiv rcx");
				if (remainder)
				{
					Line("mov rax, rdx");
				}
				Label(std::format("L_divided_{}", number));
			}

			void Binary(const ir::Instr& instr, const std::string_view arm, const std::string_view x86)
			{
				Read(instr.inputs[0], Scratch::A);
				Read(instr.inputs[1], Scratch::B);
				if (m_arm)
				{
					Line("{} x0, x0, x1", arm);
				}
				else
				{
					const bool shift{ (instr.op == ir::Op::Shl) || (instr.op == ir::Op::Shr) };
					Line("{} rax, {}", x86, shift ? "cl" : "rcx");
				}
			}

			void Compare(const ir::Instr& instr)
			{
				std::string_view arm{ "ne" };
				std::string_view x86{ "ne" };
				switch (instr.cmpKind.value_or(CmpKind::Ne))
				{
				case CmpKind::Lt: arm = "lt", x86 = "l"; break;
				case CmpKind::Le: arm = "le", x86 = "le"; break;
				case CmpKind::Eq: arm = "eq", x86 = "e"; break;
				case CmpKind::Ne: break;
				case CmpKind::Ge: arm = "ge", x86 = "ge"; break;
				case CmpKind::Gt: arm = "gt", x86 = "g"; break;
				}
				Read(instr.inputs[0], Scratch::A);
				Read(instr.inputs[1], Scratch::B);
				if (m_arm)
				{
					Line("cmp x0, x1");
					Line("cset x0, {}", arm);
					return;
				}
				Line("cmp rax, rcx");
				Line("set{} al", x86);
				Line("movzx eax, al");
			}

			void Call(const ir::Instr& instr)
			{
				const std::string back{ std::format("L_blk_{}", instr.falseTarget.value_or(BlockId{}).value) };
				JumpIfAtLeast(Depth(), MaxCallDepth, "L_overflow");
				Add(Depth(), 1);
				if (m_arm)
				{
					Line("str x30, [sp, #-16]!");
					Line("bl L_blk_{}", instr.trueTarget.value_or(BlockId{}).value);
					Line("ldr x30, [sp], #16");
				}
				else
				{
					Line("call L_blk_{}", instr.trueTarget.value_or(BlockId{}).value);
				}
				JumpTo(back);
			}

			void Instruction(const ir::Instr& instr)
			{
				switch (instr.op)
				{
				case ir::Op::Const: Immediate(Reg(Scratch::A), Bits(instr.constVal.value_or(ir::Constant{}))); break;
				case ir::Op::Copy: Read(instr.inputs[0], Scratch::A); break;
				case ir::Op::Add: Binary(instr, "add", "add"); break;
				case ir::Op::Sub: Binary(instr, "sub", "sub"); break;
				case ir::Op::Mul: Binary(instr, "mul", "imul"); break;
				case ir::Op::And: Binary(instr, "and", "and"); break;
				case ir::Op::Or: Binary(instr, "orr", "or"); break;
				case ir::Op::Xor: Binary(instr, "eor", "xor"); break;
				case ir::Op::Shl: Binary(instr, "lsl", "shl"); break;
				case ir::Op::Shr: Binary(instr, "asr", "sar"); break;
				case ir::Op::Div:
				case ir::Op::Mod: Divide(instr); break;
				case ir::Op::Neg:
					Read(instr.inputs[0], Scratch::A);
					Line("{}", m_arm ? "neg x0, x0" : "neg rax");
					break;
				case ir::Op::Not:
					Read(instr.inputs[0], Scratch::A);
					if (m_function.values[instr.inputs[0].value].type == DataType::Bool)
					{
						Line("{}", m_arm ? "eor x0, x0, #1" : "xor rax, 1");
					}
					else
					{
						Line("{}", m_arm ? "mvn x0, x0" : "not rax");
					}
					break;
				case ir::Op::Cmp: Compare(instr); break;
				case ir::Op::Jmp: JumpTo(std::format("L_blk_{}", instr.trueTarget.value_or(BlockId{}).value)); return;
				case ir::Op::BrTrue:
					Read(instr.inputs[0], Scratch::A);
					JumpIfZero(Scratch::A, std::format("L_blk_{}", instr.falseTarget.value_or(BlockId{}).value));
					JumpTo(std::format("L_blk_{}", instr.trueTarget.value_or(BlockId{}).value));
					return;
				case ir::Op::Call:
					if (instr.trueTarget && instr.falseTarget)
					{
						Call(instr);
					}
					else
					{
						Line("// call {}: only calls within one function are supported", instr.callee.value_or("?"));
					}
					return;
				case ir::Op::Ret:
					Return(instr.inputs.empty() ? std::nullopt : std::optional{ instr.inputs[0] });
					return;
				case ir::Op::Push:
					JumpIfAtLeast(Count(), StackWords, "L_overflow");
					Read(instr.inputs[0], Scratch::B);
					Indexed(true, StackOffset(), Count());
					Add(Count(), 1);
					return;
				case ir::Op::Pop:
					Move(Reg(Scratch::A), Count());
					JumpIfZero(Scratch::A, "L_empty");
					Add(Count(), -1);
					Indexed(false, StackOffset(), Count());
					Write(instr.output.value_or(ValueId{}), Scratch::B);
					return;
				case ir::Op::Load:
				case ir::Op::Store:
					Read(instr.inputs[0], Scratch::A);
					JumpIfAtLeast(Reg(Scratch::A), MemoryWords, "L_address");
					if (instr.op == ir::Op::Store)
					{
						Read(instr.inputs[1], Scratch::B);
						Indexed(true, MemoryOffset(), Reg(Scratch::A));
						return;
					}
					Indexed(false, MemoryOffset(), Reg(Scratch::A));
					Write(instr.output.value_or(ValueId{}), Scratch::B);
					return;
				}
				if (instr.output)
				{
					Write(instr.output.value_or(ValueId{}), Scratch::A);
				}
			}

			const ir::Function& m_function;
			bool m_arm;
			Allocation m_allocation;
			std::string m_text;
			std::size_t m_returns{};
			std::size_t m_labels{};
			bool m_hasCalls{ m_function.HasLocalCalls() };
		};
	} // namespace

	NativeListing EmitNative(const ir::Module& module, const NativeArch arch)
	{
		const ir::Function* const main{ module.FindFunction("main") };
		return (main != nullptr) ? Writer{ *main, arch }.Run() : NativeListing{};
	}
} // namespace asmstudio
