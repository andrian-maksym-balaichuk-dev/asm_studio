// A textarea over its highlighted copy, with a line-number gutter for breakpoints.
import { highlight, isProgram } from './highlight'

const element = <T extends HTMLElement>(id: string) => document.getElementById(id) as T

export function createEditor(onInput: () => void) {
  const source = element<HTMLTextAreaElement>('source')
  const shadow = element('shadow')
  const gutter = element('gutter')
  const breakpoints = new Set<number>()
  let current = 0
  let failing = 0

  const follow = () => {
    shadow.parentElement!.scrollTop = source.scrollTop
    shadow.parentElement!.scrollLeft = source.scrollLeft
    gutter.scrollTop = source.scrollTop
  }

  const mark = () => {
    Array.from(shadow.children).forEach((line, index) => {
      line.classList.toggle('is-current', index + 1 === current)
      line.classList.toggle('is-failing', index + 1 === failing)
    })
    Array.from(gutter.children).forEach((button, index) => {
      button.setAttribute('aria-pressed', String(breakpoints.has(index + 1)))
      button.classList.toggle('is-failing', index + 1 === failing)
    })
  }

  const paint = () => {
    const lines = source.value.split('\n')
    const cLike = isProgram(source.value)
    element('fileName').textContent = cLike ? 'program.mc' : 'program.asm'
    shadow.replaceChildren(
      ...lines.map((text) => {
        const line = document.createElement('span')
        line.className = 'line'
        // An empty block has no height.
        highlight(line, text || ' ', cLike)
        return line
      }),
    )
    while (gutter.children.length > lines.length) gutter.lastElementChild!.remove()
    while (gutter.children.length < lines.length) {
      const number = gutter.children.length + 1
      const button = document.createElement('button')
      button.type = 'button'
      button.textContent = String(number)
      button.setAttribute('aria-label', `Breakpoint on line ${number}`)
      button.addEventListener('click', () => {
        if (!breakpoints.delete(number)) breakpoints.add(number)
        mark()
      })
      gutter.append(button)
    }
    mark()
    follow()
  }

  source.addEventListener('scroll', follow)
  source.addEventListener('input', () => {
    current = 0
    failing = 0
    paint()
    onInput()
  })

  return {
    breakpoints,
    get text() {
      return source.value
    },
    set text(value: string) {
      source.value = value
      current = 0
      failing = 0
      // shortcut: breakpoints are line numbers and do not move with edits; track them if that annoys.
      breakpoints.clear()
      paint()
    },
    /** Highlights the line about to run; 0 for none. */
    show(line: number) {
      current = line
      mark()
      const target = shadow.children[line - 1] as HTMLElement | undefined
      if (target && (target.offsetTop < source.scrollTop || target.offsetTop > source.scrollTop + source.clientHeight - 40)) {
        source.scrollTop = target.offsetTop - source.clientHeight / 2
        follow()
      }
    },
    /** Marks the line an error points at; 0 for none. */
    fail(line: number) {
      failing = line
      mark()
    },
  }
}

export type Editor = ReturnType<typeof createEditor>
