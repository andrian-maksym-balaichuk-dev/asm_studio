#include <asmstudio/emit/NativeEmitter.h>
#include <asmstudio/engine/Session.h>

#include "../RandomProgram.h"

#include <gtest/gtest.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace asmstudio;

namespace
{
	struct Host
	{
		NativeArch arch;
		std::string flags;
	};

	// The processors whose output this machine can assemble and run.
	std::vector<Host> Hosts()
	{
#ifdef __APPLE__
		std::vector<Host> hosts{ { NativeArch::Arm64, "-arch arm64" } };
		if (std::system("arch -x86_64 /usr/bin/true 2>/dev/null") == 0) // NOLINT(cert-env33-c,concurrency-mt-unsafe)
		{
			hosts.push_back({ NativeArch::X64, "-arch x86_64" });
		}
		return hosts;
#elif defined(__linux__) && defined(__aarch64__)
		return { { NativeArch::Arm64, "" } };
#elif defined(__linux__) && defined(__x86_64__)
		return { { NativeArch::X64, "" } };
#else
		return {};
#endif
	}

	std::string Expected(const engine::Session& session)
	{
		const auto run{ session.Run("main") };
		return run ? engine::ValueText(run->value) : std::string{ SimErrorName(run.error()) };
	}

	// Assembles the program with a C caller, runs it and names the outcome like the simulator does.
	std::string Execute(const engine::Session& session, const Host& host, const std::filesystem::path& folder)
	{
		std::ofstream{ folder / "program.s" } << EmitNative(session.Module(), host.arch).assembly;
		std::ofstream{ folder / "main.c" }
		    << "#include <stdio.h>\n#include <unistd.h>\nint asmstudio_run(long long*);\n"
		       "int main(void) { alarm(10); long long r = 0; int e = asmstudio_run(&r); printf(\"%d %lld\", e, r); "
		       "return 0; }\n";

		const std::string build{
			std::format("cc {0} -o '{1}/program' '{1}/main.c' '{1}/program.s' 2>&1", host.flags, folder.string())
		};
		if (std::system(build.c_str()) != 0) // NOLINT(cert-env33-c,concurrency-mt-unsafe): the test assembles its output.
		{
			return "does not assemble";
		}
		const std::string command{ std::format("'{}/program'", folder.string()) };
#ifdef _WIN32
		return "not run on Windows"; // Hosts() is empty there, so nothing calls this.
#else
		// NOLINTNEXTLINE(cert-env33-c,concurrency-mt-unsafe): runs what was just built.
		const std::unique_ptr<FILE, int (*)(FILE*)> pipe{ popen(command.c_str(), "r"), pclose };
		std::array<char, 64> output{};
		if (!pipe || (std::fgets(output.data(), static_cast<int>(output.size()), pipe.get()) == nullptr))
		{
			return "crashed";
		}
		const std::string text{ output.data() };
		const std::array errors{ "division by zero", "pop from an empty stack", "address out of bounds", "stack overflow" };
		return (text.front() == '0') ? text.substr(2) : std::string{ errors.at(static_cast<std::size_t>(text.front() - '1')) };
#endif
	}

	void ExpectSameAsSimulator(const std::string& source, const std::filesystem::path& folder)
	{
		for (const auto level : { OptimizationLevel::None, OptimizationLevel::Aggressive })
		{
			auto session{ engine::Session::FromText(source) };
			ASSERT_TRUE(session.has_value()) << source;
			session->Optimize(level);
			for (const Host& host : Hosts())
			{
				ASSERT_EQ(Execute(*session, host, folder), Expected(*session)) << host.flags << '\n' << source;
			}
		}
	}

	class NativeCode : public ::testing::Test
	{
	protected:
		void SetUp() override
		{
			if (Hosts().empty())
			{
				GTEST_SKIP() << "no way to run native code here";
			}
			m_folder = std::filesystem::temp_directory_path() /
			    std::format("asmstudio_{}", ::testing::UnitTest::GetInstance()->current_test_info()->name());
			std::filesystem::create_directories(m_folder);
		}
		void TearDown() override
		{
			std::filesystem::remove_all(m_folder);
		}

		[[nodiscard]] const std::filesystem::path& Folder() const
		{
			return m_folder;
		}

	private:
		std::filesystem::path m_folder;
	};
} // namespace

TEST_F(NativeCode, MatchesTheSimulatorOnErrorsAndEdges)
{
	for (const std::string source : {
	         "mov r0, -9223372036854775808\ndiv r0, -1\nret\n",
	         "mov r0, 123456789012345\nmul r0, -987654321\nret\n",
	         "div r0, r1\nret\n",
	         "pop r0\n",
	         "load r0, 1024\n",
	         "store -1, 0\n",
	         "a:\ncall a\n",
	         "a:\npush 1\njmp a\n",
	         "call f\nret\nf:\npop r0\nret\n",
	     })
	{
		ExpectSameAsSimulator(source, Folder());
	}
}

TEST_F(NativeCode, MatchesTheSimulatorWhenRegistersSpill)
{
	std::string source{};
	for (int i{ 0 }; i < 16; ++i) { source += std::format("mov r{}, {}\n", i, i + 1); }
	source += "cmp r1, r2\njge skip\nadd r1, r2\nskip:\n";
	for (int i{ 1 }; i < 16; ++i) { source += std::format("add r0, r{}\n", i); }

	const auto session{ engine::Session::FromText(source) };
	ASSERT_TRUE(session.has_value());
	const auto listing{ EmitNative(session->Module(), NativeArch::X64) };
	EXPECT_NE(listing.assembly.find("[rbp + 0]"), std::string::npos);
	ExpectSameAsSimulator(source, Folder());
}

TEST_F(NativeCode, MatchesTheSimulatorOnRandomPrograms)
{
	std::uint32_t state{ 99 };
	for (int program{ 0 }; program < 25; ++program)
	{
		ExpectSameAsSimulator(asmstudio::testing::RandomProgram(state), Folder());
	}
}

TEST_F(NativeCode, MatchesTheSimulatorOnTheExamples)
{
	for (const auto& entry : std::filesystem::directory_iterator{ ASMSTUDIO_EXAMPLES })
	{
		std::ifstream file{ entry.path() };
		ExpectSameAsSimulator(std::string{ std::istreambuf_iterator<char>{ file }, {} }, Folder());
	}
}
