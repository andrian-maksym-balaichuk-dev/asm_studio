// Shape of the Emscripten module built into ./wasm.
declare module '*/wasm/asmstudio.js' {
  export interface Result {
    /** Set when the source does not parse; nothing else is then present. */
    error?: string
    errorLine?: number
    /** Assembly a C-like program was compiled to; empty for assembly. */
    generated: string
    ir: string
    pseudo: string
    arm64: string
    x86: string
    /** Where ARM64 code keeps each value. */
    registers: { name: string; place: string; conflicts: number }[]
    cfg: string
    explain: string
    run: string
    passes: string
    instructions: number
    /** Absent when the run failed; `run` then holds the reason. */
    value?: string
    steps?: number
  }
  export interface Step {
    line: number
    block: number
    writes: { index: number; value: string }[]
    /** index is the address. */
    memory: { index: number; value: string }[]
    /** The whole stack, when the line changed it. */
    stack?: string[]
  }
  export interface Trace {
    /** Absent when the source does not parse. */
    registers?: string[]
    steps?: Step[]
    result?: string
    error?: string
  }
  export interface Stage {
    /** Empty for the program as written. */
    pass: string
    ir: string
    instructions: number
    /** Absent when the run fails. */
    steps?: number
  }
  const create: () => Promise<{
    stages(source: string, level: number): Stage[]
    compile(source: string, level: number): Result
    debug(source: string): Trace
  }>
  export default create
}
