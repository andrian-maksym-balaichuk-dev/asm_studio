// Shape of the Emscripten module built into ./wasm.
declare module '*/wasm/asmstudio.js' {
  export interface Result {
    /** Set when the source does not parse; nothing else is then present. */
    error?: string
    ir: string
    pseudo: string
    arm64: string
    cfg: string
    explain: string
    run: string
    passes: string
    instructions: number
    /** Absent when the run failed; `run` then holds the reason. */
    value?: string
    steps?: number
  }
  const create: () => Promise<{ compile(source: string, level: number): Result }>
  export default create
}
