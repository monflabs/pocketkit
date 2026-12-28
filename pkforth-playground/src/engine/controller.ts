// The rules of a compile and of a run (as GaltaJS's ExecutionController): one of each at a time,
// a new one replaces the current one, and nothing that a replaced one still sends is shown.
import CompileWorker from './compile.worker?worker'
import type { CompileRequest, CompileResult, FromRunWorker, HowEnded, Target, ToRunWorker } from './messages'
import RunWorker from './run.worker?worker'

const COMPILE_PATIENCE = 1000 // ms before a newer compile ends one that still runs
const STOP_PATIENCE = 500 // ms for the simulator to stop by itself

/** compiles; a program can loop at compile time, so a compile may have to be killed */
export class CompileController {
  private worker = new CompileWorker()
  private id = 0
  private current: { id: number; since: number } | null = null
  private queued: CompileRequest | null = null
  private timer = 0

  constructor(private onResult: (r: CompileResult) => void) {
    this.listen()
  }

  private listen() {
    this.worker.onmessage = (e: MessageEvent<CompileResult>) => {
      if (e.data.id !== this.current?.id) return
      this.current = null
      clearTimeout(this.timer)
      if (e.data.id === this.id) this.onResult(e.data)
      this.next()
    }
  }

  private next() {
    if (!this.queued) return
    const request = this.queued
    this.queued = null
    this.current = { id: request.id, since: performance.now() }
    this.worker.postMessage(request)
  }

  private restart() {
    this.worker.terminate()
    this.worker = new CompileWorker()
    this.listen()
    this.current = null
  }

  get busy() {
    return this.current !== null || this.queued !== null
  }

  compile(request: Omit<CompileRequest, 'id'>) {
    this.queued = { ...request, id: ++this.id }
    if (!this.current) return this.next()
    clearTimeout(this.timer)
    const left = COMPILE_PATIENCE - (performance.now() - this.current.since)
    this.timer = window.setTimeout(() => {
      this.restart()
      this.next()
    }, Math.max(0, left))
  }

  /** gives up the current compile; true if there was one */
  stop(): boolean {
    if (!this.busy) return false
    clearTimeout(this.timer)
    this.queued = null
    this.id++
    if (this.current) this.restart()
    return true
  }
}

export interface RunListener {
  output(bytes: Uint8Array): void
  state(state: 'running' | 'waiting', cycles: number): void
  ended(how: HowEnded, message: string, cycles: number, ms: number): void
}

export class RunController {
  private worker = new RunWorker()
  private id = 0
  private active = false
  private cycles = 0
  private timer = 0

  constructor(private listener: RunListener) {
    this.listen()
  }

  private send(m: ToRunWorker) {
    this.worker.postMessage(m)
  }

  private listen() {
    this.worker.onmessage = (e: MessageEvent<FromRunWorker>) => {
      const m = e.data
      if (m.id !== this.id || !this.active) return
      if (m.type === 'output') {
        this.send({ type: 'ack', id: m.id })
        this.listener.output(m.bytes)
        return
      }
      this.cycles = m.cycles
      if (m.type === 'ended') this.finish(m.how, m.message, m.ms)
      else this.listener.state(m.type === 'waiting' ? 'waiting' : 'running', m.cycles)
    }
  }

  private finish(how: HowEnded, message: string, ms: number) {
    this.active = false
    clearTimeout(this.timer)
    this.listener.ended(how, message, this.cycles, ms)
  }

  get running() {
    return this.active
  }

  run(target: Target, bin: Uint8Array<ArrayBuffer>) {
    clearTimeout(this.timer)
    this.active = true
    this.cycles = 0
    this.send({ type: 'run', id: ++this.id, target, bin })
    this.listener.state('running', 0)
  }

  keys(bytes: number[]) {
    if (!this.active) return
    this.send({ type: 'keys', id: this.id, bytes })
    this.listener.state('running', this.cycles)
  }

  /** ends the run without a word: what it was running has gone */
  cancel() {
    if (!this.active) return
    clearTimeout(this.timer)
    this.active = false
    this.send({ type: 'stop', id: this.id })
  }

  stop() {
    if (!this.active) return
    const since = performance.now()
    this.send({ type: 'stop', id: this.id })
    clearTimeout(this.timer)
    this.timer = window.setTimeout(() => {
      this.worker.terminate()
      this.worker = new RunWorker()
      this.listen()
      this.finish('stopped', '', performance.now() - since)
    }, STOP_PATIENCE)
  }
}
