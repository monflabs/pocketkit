// Runs one program at a time, in slices of a few milliseconds. Between two slices the worker
// receives the keys and the request to stop, and sends the output.
import { loadProgram } from './load'
import type { FromRunWorker, HowEnded, Target, ToRunWorker } from './messages'
import { Simulator, Stop, type SimModule } from './simulator'

const SLICE_MS = 10
const MAX_UNREAD = 4 // outputs that the page has not taken yet, before the program must wait

interface Run {
  id: number
  sim: Simulator
  cycles: number // of a slice
  start: number
  unread: number
  paused: boolean // until a key comes or the page has read the output
  told: number // when the page last heard of the cycles
}

let run: Run | null = null
let wanted = 0 // the id of the last run asked for
let early: number[] = [] // keys typed while the simulator loads
const programs = new Map<Target, ReturnType<typeof loadProgram<SimModule>>>()

const send = (m: FromRunWorker) => self.postMessage(m)

// a message to itself: the browser handles the page's messages first, and unlike setTimeout
// it is not slowed down
const channel = new MessageChannel()
let pending = false // one message at most, also when a run replaces another
channel.port1.onmessage = () => {
  pending = false
  slice()
}
function next() {
  if (!pending) channel.port2.postMessage(0)
  pending = true
}

function flush(r: Run) {
  const bytes = r.sim.output()
  if (!bytes.length) return
  r.unread++
  send({ type: 'output', id: r.id, bytes })
}

function end(r: Run, how: HowEnded, message = '') {
  flush(r)
  run = null
  send({ type: 'ended', id: r.id, how, message, cycles: r.sim.cycles, ms: performance.now() - r.start })
}

function slice() {
  const r = run
  if (!r || r.paused) return
  const t = performance.now()
  const before = r.sim.cycles
  const why = r.sim.run(r.cycles)
  const ms = performance.now() - t
  if (why === Stop.Returned) return end(r, 'returned')
  if (why === Stop.Error) return end(r, 'error', r.sim.message)
  if (why === Stop.Slice) {
    // towards SLICE_MS, at most 4 times more or less at once
    const ratio = Math.min(4, Math.max(0.25, SLICE_MS / Math.max(ms, 0.1)))
    r.cycles = Math.max(1000, Math.round((r.sim.cycles - before) * ratio))
  }
  flush(r)
  if (why === Stop.Input) {
    r.paused = true
    send({ type: 'waiting', id: r.id, cycles: r.sim.cycles })
    return
  }
  if (t - r.told > 200) {
    r.told = t
    send({ type: 'progress', id: r.id, cycles: r.sim.cycles })
  }
  if (r.unread >= MAX_UNREAD) r.paused = true
  else next()
}

function resume(r: Run) {
  if (!r.paused) return
  r.paused = false
  next()
}

async function start(id: number, target: Target, bin: Uint8Array) {
  run = null
  wanted = id
  early = []
  const begun = performance.now()
  try {
    if (!programs.has(target)) programs.set(target, loadProgram<SimModule>(`${target}sim`))
    const { factory, module } = await programs.get(target)!
    const sim = await Simulator.load(factory, module, bin)
    if (wanted !== id) return // stopped or replaced meanwhile
    for (const b of early) sim.key(b)
    run = { id, sim, cycles: 100000, start: performance.now(), unread: 0, paused: false, told: 0 }
    next()
  } catch (e) {
    programs.delete(target)
    if (wanted !== id) return
    const message = e instanceof Error ? e.message : String(e)
    send({ type: 'ended', id, how: 'error', message, cycles: 0, ms: performance.now() - begun })
  }
}

self.onmessage = (e: MessageEvent<ToRunWorker>) => {
  const m = e.data
  if (m.type === 'run') return void start(m.id, m.target, m.bin)
  if (m.id !== wanted) return
  switch (m.type) {
    case 'keys':
      if (!run) early.push(...m.bytes)
      else {
        for (const b of m.bytes) run.sim.key(b)
        if (run.unread < MAX_UNREAD) resume(run)
      }
      break
    case 'ack':
      if (run) {
        const full = run.unread >= MAX_UNREAD
        run.unread--
        if (full) resume(run)
      }
      break
    case 'stop':
      wanted = 0
      if (run) end(run, 'stopped')
      else send({ type: 'ended', id: m.id, how: 'stopped', message: '', cycles: 0, ms: 0 })
      break
  }
}
