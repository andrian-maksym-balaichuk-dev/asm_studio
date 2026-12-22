// The command line under the editor. It only presses the page's own buttons and links.
import { crash } from './effects'

const sections = ['playground', 'assembly', 'language', 'modules']

const buttons = (group: string) => [...document.querySelectorAll<HTMLButtonElement>(`#${group} button`)]
const names = (group: string) => buttons(group).map((button) => button.textContent!.toLowerCase())

/** Runs one command and returns the reply to print. */
function answer(command: string): string {
  if (command === 'help') {
    return [
      `view:     ${names('tabs').join(' | ')}`,
      `optimize: ${names('level').join(' | ')}`,
      `example:  ${names('examples').join(' | ')}`,
      `debug:    ${names('debugbar').join(' | ')}`,
      `go to:    ${sections.join(' | ')}`,
      'other:    ls | github | clear | help',
    ].join('\n')
  }
  if (command === 'clear') return ''
  if (command === 'ls') return names('examples').join('  ')
  if (command === 'segfault') {
    crash()
    return 'oh no…'
  }
  if (command === 'github') {
    window.open('https://github.com/andrian-maksym-balaichuk-dev/asm_studio', '_blank', 'noopener,noreferrer')
    return 'opening GitHub…'
  }
  if (sections.includes(command)) {
    document.getElementById(command)!.scrollIntoView()
    return `opening ${command}…`
  }
  for (const group of ['tabs', 'level', 'examples', 'debugbar']) {
    const button = buttons(group).find((candidate) => {
      const name = candidate.textContent!.toLowerCase()
      return name === command || name === `${command}.asm` || name === `${command}.mc`
    })
    if (button) {
      button.click()
      return `${button.textContent} selected`
    }
  }
  return `command not found: ${command}. Type "help".`
}

export function startShell() {
  const input = document.getElementById('command') as HTMLInputElement
  const reply = document.getElementById('reply')!
  const past: string[] = []
  let cursor = 0

  document.getElementById('prompt')!.addEventListener('submit', (event) => {
    event.preventDefault()
    const command = input.value.trim().replace(/\s+/g, ' ').toLowerCase()
    if (!command) return
    past.push(command)
    cursor = past.length
    input.value = ''
    reply.textContent = answer(command)
  })

  // Arrow keys walk through earlier commands.
  input.addEventListener('keydown', (event) => {
    if (event.key !== 'ArrowUp' && event.key !== 'ArrowDown') return
    event.preventDefault()
    cursor = Math.max(0, Math.min(past.length, cursor + (event.key === 'ArrowUp' ? -1 : 1)))
    input.value = past[cursor] ?? ''
  })
}
