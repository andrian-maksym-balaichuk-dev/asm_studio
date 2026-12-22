import { Graphviz } from '@hpcc-js/wasm-graphviz'
import { startEffects } from './effects'
import { highlight } from './highlight'
import { startShell } from './shell'
import './style.css'
import createEngine, { type Result } from './wasm/asmstudio.js'

const views = { run: 'run', ir: 'IR', pseudo: 'pseudo asm', arm64: 'ARM64', cfg: 'CFG', explain: 'explain' } as const
type View = keyof typeof views

const examples = import.meta.glob<string>('../../examples/*.asm', { query: '?raw', import: 'default', eager: true })

const element = <T extends HTMLElement>(id: string) => document.getElementById(id) as T
const source = element<HTMLTextAreaElement>('source')
const shadow = element('shadow')
const output = element('output')

let level = 0
let view: View = 'run'
let render = () => {}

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

// The copy behind the textarea needs the extra line a trailing newline creates.
const paint = () => highlight(shadow, `${source.value}\n`)
const follow = () => {
  shadow.parentElement!.scrollTop = source.scrollTop
  shadow.parentElement!.scrollLeft = source.scrollLeft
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
    source.value = text
    paint()
    follow()
    render()
  })
})
source.value = exampleList[0]?.[1] ?? ''
paint()
startEffects()

async function start() {
  const [engine, graphviz] = await Promise.all([createEngine(), Graphviz.load()])

  render = () => {
    const result = engine.compile(source.value, level)
    showStatus(result)
    element('outputName').textContent = result.error ? 'error' : views[view]
    output.className = result.error ? 'output error' : 'output'
    if (!result.error && view === 'cfg') {
      // The SVG comes from Graphviz, which escapes every label.
      output.innerHTML = graphviz.dot(result.cfg)
      return
    }
    const pre = document.createElement('pre')
    if (result.error) pre.textContent = result.error
    else highlight(pre, result[view])
    output.replaceChildren(pre)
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
  source.addEventListener('input', () => {
    paint()
    follow()
    clearTimeout(pending)
    pending = window.setTimeout(render, 250)
  })
  source.addEventListener('scroll', follow)
  startShell()
  render()
}

start().catch((error: unknown) => {
  output.className = 'output error'
  output.textContent = `Failed to load: ${String(error)}`
})
