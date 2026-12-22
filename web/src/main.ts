import { Graphviz } from '@hpcc-js/wasm-graphviz'
import { createDebugger } from './debugger'
import { createEditor } from './editor'
import { startEffects } from './effects'
import { highlight } from './highlight'
import { showStages } from './passes'
import { restore, save, share } from './share'
import { startShell } from './shell'
import './style.css'
import createEngine, { type Result } from './wasm/asmstudio.js'

const views = { run: 'run', generated: 'compiled', ir: 'IR', pseudo: 'pseudo asm', arm64: 'ARM64', x86: 'x86-64', registers: 'registers', cfg: 'CFG', explain: 'explain', passes: 'passes' } as const
type View = keyof typeof views

const examples = import.meta.glob<string>('../../examples/*.{asm,mc}', { query: '?raw', import: 'default', eager: true })

const element = <T extends HTMLElement>(id: string) => document.getElementById(id) as T
const output = element('output')

let level = 0
let view: View = 'run'
let render = () => {}
let edited = () => {}
let loaded = () => {}
const editor = createEditor(() => edited())

const allocation = (registers: Result['registers']) =>
  [
    'ARM64 registers, by graph coloring: values alive at the same time never share one.',
    '',
    'value     kept in    conflicts',
    ...registers.map(({ name, place, conflicts }) => `${name.padEnd(10)}${place.padEnd(11)}${conflicts}`),
  ].join('\n')

/** Marks the pressed button among its siblings. */
function press(button: Element) {
  for (const other of button.parentElement!.children) other.setAttribute('aria-pressed', String(other === button))
}

function addButton(group: string, label: string, pressed: boolean, onClick: () => void) {
  const button = document.createElement('button')
  button.type = 'button'
  button.textContent = label
  button.setAttribute('aria-pressed', String(pressed))
  button.addEventListener('click', () => {
    press(button)
    onClick()
  })
  element(group).append(button)
}

function stage(id: string, state: 'ran' | 'skipped' | 'failed' | 'waiting', label: string = state) {
  const box = element(id)
  box.className = `stage is-${state}`
  box.querySelector('b')!.textContent = label
}

function showStatus(result: Result) {
  const parsed = !result.error
  stage('stageParse', parsed ? 'ran' : 'failed')
  stage('stageOptimize', !parsed ? 'waiting' : result.passes ? 'ran' : 'skipped', parsed && level > 0 && !result.passes ? 'no change' : undefined)
  stage('stageRun', !parsed ? 'waiting' : result.value === undefined ? 'failed' : 'ran')
  element('statValue').textContent = result.value ?? '—'
  element('statSteps').textContent = result.steps?.toString() ?? '—'
  element('statSize').textContent = parsed ? String(result.instructions) : '—'
  element('passes').textContent = !parsed || level === 0 ? '' : result.passes ? `passes that changed the IR: ${result.passes}` : 'no pass changed the IR'
}

const exampleList = Object.entries(examples)
exampleList.forEach(([path, text], index) => {
  addButton('examples', path.split('/').pop()!, index === 0, () => {
    editor.text = text
    loaded()
  })
})
const restored = restore()
editor.text = restored ?? exampleList[0]?.[1] ?? ''
if (restored !== undefined) {
  for (const button of element('examples').children) button.setAttribute('aria-pressed', 'false')
}
element('share').addEventListener('click', async () => {
  element('shared').textContent = await share(editor.text)
})
startEffects()

async function start() {
  const [engine, graphviz] = await Promise.all([createEngine(), Graphviz.load()])

  // Lights the CFG block the debugger is in; optimized graphs have other blocks.
  const markBlock = () => {
    for (const node of output.querySelectorAll('g.node')) {
      const title = node.querySelector('title')?.textContent
      node.classList.toggle('is-current', level === 0 && title === `main_blk_${debug.block}`)
    }
  }
  const debug = createDebugger(editor, (text) => engine.debug(text), markBlock)

  const draw = () => {
    const result = engine.compile(editor.text, level)
    showStatus(result)
    editor.fail(result.errorLine ?? 0)
    element('outputName').textContent = result.error ? 'error' : views[view]
    output.className = result.error ? 'output error' : 'output'
    if (!result.error && view === 'cfg') {
      // The SVG comes from Graphviz, which escapes every label.
      output.innerHTML = graphviz.dot(result.cfg)
      markBlock()
      return
    }
    const pre = document.createElement('pre')
    if (result.error) pre.textContent = result.error
    else if (view === 'passes') return showStages(output, engine.stages(editor.text, level), 1)
    else if (view === 'registers') pre.textContent = allocation(result.registers)
    else if (view === 'generated' && !result.generated) pre.textContent = 'This program is assembly already. Pick an .mc example to see what it compiles to.'
    else highlight(pre, result[view])
    output.replaceChildren(pre)
  }

  // A crash inside the WASM module must not leave the previous result on screen.
  render = () => {
    try {
      draw()
    } catch (error) {
      output.className = 'output error'
      output.textContent = `The compiler crashed: ${String(error)}. Reload the page.`
    }
  }

  for (const [key, label] of Object.entries(views)) {
    addButton('tabs', label, key === view, () => {
      view = key as View
      render()
    })
  }

  for (const button of element('level').children) {
    button.addEventListener('click', () => {
      press(button)
      level = Number((button as HTMLElement).dataset.level)
      render()
    })
  }

  let pending = 0
  edited = () => {
    save(editor.text)
    element('shared').textContent = ''
    debug.reset()
    clearTimeout(pending)
    pending = window.setTimeout(render, 250)
  }
  // A whole new program is compiled at once; only typing waits.
  loaded = () => {
    save(editor.text)
    element('shared').textContent = ''
    debug.reset()
    render()
  }
  debug.reset()
  startShell()
  render()
}

start().catch((error: unknown) => {
  output.className = 'output error'
  output.textContent = `Failed to load: ${String(error)}`
})
