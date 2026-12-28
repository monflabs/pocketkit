// What the page does, apart from showing it: the open snippet, its compiles and its runs. The
// components read `state` (useSession) and call the methods.
import { useSyncExternalStore } from 'react'
import { ConsoleText } from '../engine/console'
import { CompileController, RunController } from '../engine/controller'
import { parseDiagnostic, type Diagnostic } from '../engine/diagnostics'
import { TARGET_NAMES, type CompileResult, type HowEnded, type Target } from '../engine/messages'
import { find, isTarget, loadLibrary, loadSnippet, SCRATCHPAD, supports, targetNames, type SnippetNode } from './snippets'
import { load, save } from './storage'

const COMPILE_DELAY = 500 // ms after an edit
const SAVE_DELAY = 1000 // ms after an edit of the scratchpad

const FIRST_SCRATCHPAD = `\\ Your own program: it is kept in this browser.

: MAIN
  ." Hello" CR ;
`

export interface Settings {
  target: Target // the visitor's choice; a snippet can be for other targets only
  optimize: 'speed' | 'size' | 'none'
  comments: 'none' | 'lines' | 'code'
  float: 'f32' | 'f32-stack' | 'f64' | 'f64-stack'
  auto: boolean
  wrap: boolean
  preserve: boolean
  theme: 'system' | 'light' | 'dark'
}

const DEFAULTS: Settings = {
  target: 'z80',
  optimize: 'speed',
  comments: 'lines',
  float: 'f32',
  auto: true,
  wrap: true,
  preserve: false,
  theme: 'system',
}

export type Activity = 'idle' | 'compiling' | 'running' | 'waiting' | HowEnded | 'failed' | 'stopped compiling'

export interface State {
  library: SnippetNode[]
  node: SnippetNode | null
  readme: string
  files: Record<string, string> // as opened, or as typed
  file: string // the one shown
  opened: number // changes when the editor must take new texts
  dirty: boolean // a snippet of the library with edits, which will be lost
  settings: Settings
  target: Target // the one in use
  notice: string
  tab: 'console' | 'assembly' // of the results
  pane: 'snippets' | 'code' | 'results' // the one that a narrow screen shows
  activity: Activity
  detail: string // the simulator's message
  cycles: number
  ms: number
  asm: string
  asmTarget: Target
  bytes: number
  stale: boolean // asm is of an earlier text: the current one does not compile
  diagnostics: Diagnostic[]
}

export class Session {
  state: State
  readonly console = new ConsoleText()
  private listeners = new Set<() => void>()
  private consoleListeners = new Set<() => void>()
  private consoleVersion = 0
  private frame = 0
  private compileTimer = 0 // not 0: an edit will be compiled soon
  private saveTimer = 0
  private compiled: CompileResult | null = null // of the current text, target and options
  private runAfter = false // Execute was asked for while there was something to compile
  private opening = 0
  /** the keyboard goes to the console: set by the console, called when Execute starts a run */
  focusConsole: () => void = () => {}
  /** set by the editor */
  placeCursor: (d: Diagnostic) => void = () => {}

  private compiler = new CompileController((r) => this.onCompiled(r))
  private runner = new RunController({
    output: (bytes) => {
      this.console.write(bytes)
      this.consoleChanged()
    },
    state: (activity, cycles) => this.set({ activity, cycles }),
    ended: (how, message, cycles, ms) => {
      if (how === 'error') this.say('error', message)
      this.set({ activity: how, detail: message, cycles, ms })
    },
  })

  constructor() {
    const settings = { ...DEFAULTS, ...load<Partial<Settings>>('settings', {}) }
    if (!isTarget(settings.target)) settings.target = DEFAULTS.target
    this.state = {
      library: [], node: null, readme: '', files: {}, file: 'main.fs', opened: 0, dirty: false,
      settings, target: settings.target, notice: '',
      tab: 'console', pane: 'code',
      activity: 'idle', detail: '', cycles: 0, ms: 0,
      asm: '', asmTarget: settings.target, bytes: 0, stale: false, diagnostics: [],
    }
  }

  // ---- what the components listen to

  subscribe = (f: () => void) => {
    this.listeners.add(f)
    return () => void this.listeners.delete(f)
  }
  subscribeConsole = (f: () => void) => {
    this.consoleListeners.add(f)
    return () => void this.consoleListeners.delete(f)
  }
  getConsoleVersion = () => this.consoleVersion

  private set(change: Partial<State>) {
    this.state = { ...this.state, ...change }
    for (const f of this.listeners) f()
  }

  private consoleChanged() {
    if (this.frame) return
    this.frame = requestAnimationFrame(() => {
      this.frame = 0
      this.consoleVersion++
      for (const f of this.consoleListeners) f()
    })
  }

  private say(kind: 'error' | 'note', text: string) {
    this.console.message(kind, text)
    this.consoleChanged()
  }

  // ---- snippets

  /** the library, then the snippet and the target of the page's address */
  async start() {
    const query = new URLSearchParams(location.search)
    const target = query.get('target')
    let notice = ''
    if (isTarget(target)) this.setSettings({ target })
    else if (target) notice = `There is no target ${target}.`
    try {
      this.set({ library: await loadLibrary() })
    } catch (e) {
      notice = `The snippets could not be loaded (${e instanceof Error ? e.message : e}).`
    }
    const all = [SCRATCHPAD, ...this.state.library]
    const wanted = query.get('snippet')
    const node = wanted ? find(all, wanted) : find(all, load('snippet', ''))
    if (wanted && !node) notice = `There is no snippet ${wanted}.`
    await this.open(node ?? all[1] ?? SCRATCHPAD)
    if (notice) this.set({ notice })
    addEventListener('pagehide', () => this.saveScratchpad())
    addEventListener('visibilitychange', () => this.saveScratchpad())
    addEventListener('beforeunload', (e) => {
      if (this.state.dirty) e.preventDefault()
    })
  }

  /** opens a snippet; the caller has asked about the edits that this discards */
  async open(node: SnippetNode) {
    const id = ++this.opening
    this.saveScratchpad()
    let loaded
    try {
      loaded = node === SCRATCHPAD ? { files: { 'main.fs': load('scratchpad', FIRST_SCRATCHPAD) }, readme: '' } : await loadSnippet(node)
    } catch (e) {
      if (id === this.opening) this.set({ notice: `${node.name} could not be loaded (${e instanceof Error ? e.message : e}).` })
      return
    }
    if (id !== this.opening) return // another one was opened meanwhile
    clearTimeout(this.compileTimer)
    this.compileTimer = 0
    this.compiler.stop()
    this.runner.cancel()
    this.compiled = null
    this.runAfter = false
    this.console.clear()
    this.consoleChanged()
    const { settings } = this.state
    const target = supports(node, settings.target) ? settings.target : node.targets![0]
    this.set({
      node, readme: loaded.readme, files: loaded.files, file: 'main.fs', opened: this.state.opened + 1, dirty: false, target,
      notice: target === settings.target ? '' : `${node.name} is only for: ${targetNames(node)}. The next snippet goes back to the ${TARGET_NAMES[settings.target]}.`,
      activity: 'idle', detail: '', cycles: 0, ms: 0, asm: '', bytes: 0, stale: false, diagnostics: [],
    })
    save('snippet', node.url)
    this.showAddress()
    if (node.files) this.compile()
  }

  private showAddress() {
    const { node, target } = this.state
    if (node) history.replaceState(null, '', `?${new URLSearchParams({ snippet: node.url, target })}`)
  }

  private saveScratchpad() {
    if (!this.saveTimer) return
    clearTimeout(this.saveTimer)
    this.saveTimer = 0
    if (!save('scratchpad', this.state.files['main.fs']))
      this.set({ notice: 'This browser does not let the page keep the scratchpad: copy it before you leave.' })
  }

  show(change: Partial<Pick<State, 'tab' | 'pane'>>) {
    this.set(change)
  }

  /** shows a place in the editor */
  goTo(d: Diagnostic) {
    this.set({ file: d.file, pane: 'code' })
    setTimeout(() => this.placeCursor(d)) // once it is shown
  }

  showFile(file: string) {
    this.set({ file })
  }

  dismissNotice() {
    this.set({ notice: '' })
  }

  edit(file: string, text: string) {
    const scratchpad = this.state.node === SCRATCHPAD
    this.set({ files: { ...this.state.files, [file]: text }, dirty: !scratchpad })
    if (scratchpad) {
      clearTimeout(this.saveTimer)
      this.saveTimer = window.setTimeout(() => this.saveScratchpad(), SAVE_DELAY)
    }
    this.compiled = null
    clearTimeout(this.compileTimer)
    this.compileTimer = window.setTimeout(() => this.compile(), COMPILE_DELAY)
  }

  // ---- settings

  setSettings(change: Partial<Settings>) {
    const settings = { ...this.state.settings, ...change }
    save('settings', settings)
    this.set({ settings })
    if (change.target) {
      this.set({ target: change.target, notice: '' })
      this.showAddress()
    }
    if (change.target || change.optimize || change.comments || change.float) this.compile()
  }

  // ---- compiles and runs

  private compile() {
    const { node, target, settings, files } = this.state
    clearTimeout(this.compileTimer)
    this.compileTimer = 0
    if (!node?.files) return
    this.compiled = null
    const options = ['--comments', settings.comments, ...(node.options ?? [])]
    if (settings.optimize !== 'speed') options.push(settings.optimize === 'size' ? '--size' : '--no-opt')
    if (!options.includes('--float')) options.push('--float', settings.float)
    // a program that runs goes on until the new one replaces it
    if (!this.runner.running) this.set({ activity: 'compiling' })
    this.compiler.compile({ target, options, files })
  }

  private onCompiled(r: CompileResult) {
    if (this.compileTimer) return // of a text edited since
    const run = this.runAfter || this.state.settings.auto
    const asked = this.runAfter
    this.runAfter = false
    const diagnostics = r.messages.map(parseDiagnostic).filter((d) => d !== null)
    if (!r.ok) {
      if (run) this.runner.cancel()
      if (run || !this.runner.running) {
        this.clearForNew()
        for (const m of r.messages) this.say('error', m)
        this.set({ activity: 'failed', detail: '', cycles: 0, ms: 0 })
      }
      this.set({ stale: true, diagnostics, ...(this.state.asm ? {} : { asm: r.asm, asmTarget: this.state.target }) })
      return
    }
    this.compiled = r
    this.set({ asm: r.asm, asmTarget: this.state.target, bytes: r.bin.length, stale: false, diagnostics })
    if (run) this.run(r, asked)
    else if (!this.runner.running) this.set({ activity: 'idle' })
  }

  private clearForNew() {
    if (!this.state.settings.preserve) this.clearConsole()
  }

  private run(r: CompileResult, focus: boolean) {
    this.clearForNew()
    for (const m of r.messages) this.say('note', m)
    this.set({ detail: '', ms: 0 })
    this.runner.run(this.state.target, r.bin)
    if (focus) this.focusConsole()
  }

  execute() {
    if (!this.state.node?.files) return
    if (this.compiled) return this.run(this.compiled, true)
    this.runAfter = true
    this.compile()
  }

  stop() {
    this.runAfter = false
    if (this.compiler.stop()) this.set({ activity: 'stopped compiling' })
    this.runner.stop()
  }

  keys(bytes: number[]) {
    this.runner.keys(bytes)
  }

  clearConsole() {
    this.console.clear()
    this.consoleChanged()
  }
}

export const session = new Session()

export const useSession = () => useSyncExternalStore(session.subscribe, () => session.state)
export const useConsole = () => useSyncExternalStore(session.subscribeConsole, session.getConsoleVersion)
