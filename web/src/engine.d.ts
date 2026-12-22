// Shape of the Emscripten module built into ./wasm.
declare module '*/wasm/asmstudio.js' {
  interface Result {
    error?: string
    ir: string
    pseudo: string
    arm64: string
    cfg: string
    explain: string
    run: string
  }
  const create: () => Promise<{ compile(source: string, level: number): Result }>
  export default create
}
