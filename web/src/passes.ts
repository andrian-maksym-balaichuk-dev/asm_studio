// One button per change the optimizer made, and the IR lines that change added and removed.
import type { Stage } from './wasm/asmstudio.js'

type Line = [kind: ' ' | '-' | '+', text: string]

/** Line diff by longest common subsequence. */
export function diff(before: string[], after: string[]): Line[] {
  const common = Array.from({ length: before.length + 1 }, () => new Uint16Array(after.length + 1))
  for (let i = before.length - 1; i >= 0; i--) {
    for (let j = after.length - 1; j >= 0; j--) {
      common[i][j] = before[i] === after[j] ? common[i + 1][j + 1] + 1 : Math.max(common[i + 1][j], common[i][j + 1])
    }
  }
  const lines: Line[] = []
  let i = 0
  let j = 0
  while (i < before.length || j < after.length) {
    if (i < before.length && j < after.length && before[i] === after[j]) {
      lines.push([' ', before[i]])
      i++
      j++
    } else if (j >= after.length || (i < before.length && common[i + 1][j] >= common[i][j + 1])) {
      lines.push(['-', before[i++]])
    } else {
      lines.push(['+', after[j++]])
    }
  }
  return lines
}

export function showStages(output: HTMLElement, stages: Stage[], selected: number) {
  if (stages.length < 2) {
    output.textContent = 'No pass changed the IR at this level. Pick basic or aggressive, or try another program.'
    return
  }
  const index = Math.min(Math.max(selected, 1), stages.length - 1)
  const before = stages[index - 1]
  const after = stages[index]

  const bar = document.createElement('div')
  bar.className = 'tabs'
  stages.slice(1).forEach((stage, offset) => {
    const button = document.createElement('button')
    button.type = 'button'
    button.textContent = `${offset + 1}. ${stage.pass}`
    button.setAttribute('aria-pressed', String(offset + 1 === index))
    button.addEventListener('click', () => showStages(output, stages, offset + 1))
    bar.append(button)
  })

  const summary = document.createElement('p')
  summary.textContent =
    `instructions ${before.instructions} → ${after.instructions} · steps ${before.steps ?? '—'} → ${after.steps ?? '—'}` +
    ` · since the start: ${stages[0].instructions} → ${after.instructions}, ${stages[0].steps ?? '—'} → ${after.steps ?? '—'}`

  const code = document.createElement('pre')
  for (const [kind, text] of diff(before.ir.split('\n'), after.ir.split('\n'))) {
    const line = document.createElement('span')
    line.className = kind === '+' ? 'line added' : kind === '-' ? 'line removed' : 'line'
    line.textContent = `${kind} ${text}`
    code.append(line)
  }
  output.replaceChildren(bar, summary, code)
}
