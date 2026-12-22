// Steps through a recorded run: position p means p lines have executed.
import type { Trace } from './wasm/asmstudio.js'
import type { Editor } from './editor'

const element = <T extends HTMLElement>(id: string) => document.getElementById(id) as T

export function createDebugger(editor: Editor, record: (source: string) => Trace, onMove: () => void) {
  let trace: Trace | undefined
  let position = 0
  let block: number | undefined

  const slider = element<HTMLInputElement>('timeline')
  const status = element('debugStatus')
  const registers = element('registers')
  const heap = element('heap')

  const show = () => {
    const steps = trace?.steps ?? []
    const next = steps[position]
    const finished = trace !== undefined && position === steps.length
    const failed = finished && trace!.error !== undefined

    const values = (trace?.registers ?? []).map(() => '0')
    for (const step of steps.slice(0, position)) {
      for (const write of step.writes) values[write.index] = write.value
    }
    const changed = new Set(steps[position - 1]?.writes.map((write) => write.index))
    registers.replaceChildren(
      ...(trace?.registers ?? []).map((name, index) => {
        const box = document.createElement('div')
        box.className = changed.has(index) ? 'stat is-active' : 'stat'
        const value = document.createElement('strong')
        value.textContent = values[index]
        const label = document.createElement('small')
        label.textContent = name
        box.append(value, label)
        return box
      }),
    )

    const memory = new Map<number, string>()
    let stack: string[] = []
    for (const step of steps.slice(0, position)) {
      for (const write of step.memory) memory.set(write.index, write.value)
      stack = step.stack ?? stack
    }
    const words = [...memory].sort(([a], [b]) => a - b).map(([address, value]) => `[${address}]=${value}`)
    heap.textContent = [stack.length ? `stack: ${stack.join(' ')}` : '', words.length ? `memory: ${words.join(' ')}` : '']
      .filter(Boolean)
      .join('\n')

    slider.max = String(steps.length)
    slider.value = String(position)
    editor.show(next?.line ?? 0)
    // A failing step is recorded last, so it is the line before the end.
    editor.fail(failed ? (steps.at(-1)?.line ?? 0) : 0)
    block = next?.block

    if (!trace) status.textContent = 'Step through the program as written. Click a line number for a breakpoint.'
    else if (failed) status.textContent = `stopped after ${steps.length} lines: ${trace.error}`
    else if (finished) status.textContent = `returned ${trace.result ?? '—'} after ${steps.length} lines`
    else status.textContent = `${position} of ${steps.length} lines run · next: line ${next!.line}`
    onMove()
  }

  const go = (target: (steps: NonNullable<Trace['steps']>) => number) => {
    trace ??= record(editor.text)
    if (!trace.steps) {
      status.textContent = 'fix the error first'
      trace = undefined
      return
    }
    position = Math.max(0, Math.min(trace.steps.length, target(trace.steps)))
    show()
  }

  const actions: Record<string, () => void> = {
    restart: () => go(() => 0),
    back: () => go(() => position - 1),
    step: () => go(() => position + 1),
    continue: () =>
      go((steps) => {
        const hit = steps.findIndex((step, index) => index > position && editor.breakpoints.has(step.line))
        return hit < 0 ? steps.length : hit
      }),
  }
  for (const button of element('debugbar').querySelectorAll<HTMLButtonElement>('button')) {
    button.addEventListener('click', actions[button.textContent!])
  }
  slider.addEventListener('input', () => {
    // Read before go(): recording can redraw and move the slider.
    const wanted = Number(slider.value)
    go(() => wanted)
  })

  return {
    /** Block of the line about to run, while stepping. */
    get block() {
      return block
    },
    /** Forgets the recording; call when the source changes. */
    reset() {
      trace = undefined
      position = 0
      show()
    },
  }
}
