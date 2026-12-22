import { Graphviz } from '@hpcc-js/wasm-graphviz'
import './style.css'
import createEngine from './wasm/asmstudio.js'

const views = { run: 'Run', ir: 'IR', pseudo: 'Pseudo asm', arm64: 'ARM64', cfg: 'CFG', explain: 'Explain' } as const
type View = keyof typeof views

const examples = import.meta.glob<string>('../../examples/*.asm', { query: '?raw', import: 'default', eager: true })

const element = <T extends HTMLElement>(id: string) => document.getElementById(id) as T
const source = element<HTMLTextAreaElement>('source')
const level = element<HTMLSelectElement>('level')
const example = element<HTMLSelectElement>('example')
const output = element<HTMLDivElement>('output')

for (const [path, text] of Object.entries(examples)) {
  example.add(new Option(path.split('/').pop()!.replace('.asm', ''), text))
}
source.value = example.value

async function start() {
  const [engine, graphviz] = await Promise.all([createEngine(), Graphviz.load()])
  let view: View = 'run'

  const render = () => {
    const result = engine.compile(source.value, Number(level.value))
    output.className = result.error ? 'error' : ''
    if (!result.error && view === 'cfg') {
      // The SVG comes from Graphviz, which escapes every label.
      output.innerHTML = graphviz.dot(result.cfg)
      return
    }
    const pre = document.createElement('pre')
    pre.textContent = result.error ?? result[view]
    output.replaceChildren(pre)
  }

  for (const [key, label] of Object.entries(views)) {
    const button = document.createElement('button')
    button.type = 'button'
    button.textContent = label
    button.setAttribute('aria-pressed', String(key === view))
    button.addEventListener('click', () => {
      view = key as View
      for (const other of element('tabs').children) other.setAttribute('aria-pressed', String(other === button))
      render()
    })
    element('tabs').append(button)
  }

  let pending = 0
  source.addEventListener('input', () => {
    clearTimeout(pending)
    pending = window.setTimeout(render, 250)
  })
  level.addEventListener('change', render)
  example.addEventListener('change', () => {
    source.value = example.value
    render()
  })
  render()
}

start().catch((error: unknown) => {
  output.className = 'error'
  output.textContent = `Failed to load: ${String(error)}`
})
