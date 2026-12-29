// The WebAssembly programs of public/wasm/ in Node, and the native ones to compare with.
import { execFileSync, spawnSync } from 'node:child_process'
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { dirname, join } from 'node:path'
import { pathToFileURL } from 'node:url'
import type { Factory } from '../../src/engine/compiler'
import type { Target } from '../../src/engine/messages'
import { Simulator, Stop, type SimModule } from '../../src/engine/simulator'

const ROOT = join(import.meta.dirname, '..', '..')
const WASM = join(ROOT, 'public', 'wasm')
const PKFORTH = join(ROOT, '..', 'pkforth')
const SIMS: Partial<Record<Target, string>> = { '6502': 'm6502sim', '6809': 'm6809sim', '8086': 'i86sim' } // the others: TARGETsim

export async function program<T>(name: string): Promise<{ factory: Factory<T>; module: WebAssembly.Module }> {
  const js = await import(/* @vite-ignore */ pathToFileURL(join(WASM, `${name}.mjs`)).href)
  return { factory: js.default, module: await WebAssembly.compile(readFileSync(join(WASM, `${name}.wasm`))) }
}

/** On Windows the native tools end the lines of their text with CR LF; the WebAssembly ones never do. */
const lines = (text: string) => (process.platform === 'win32' ? text.replaceAll('\r\n', '\n') : text)

/** what the native pkforth and simulator make of a program */
export function native(target: Target, source: string | Record<string, string>, options: string[], keys: string) {
  const dir = mkdtempSync(join(tmpdir(), 'pkforth-'))
  try {
    for (const [file, text] of Object.entries(typeof source === 'string' ? { 'main.fs': source } : source)) {
      mkdirSync(dirname(join(dir, file)), { recursive: true })
      writeFileSync(join(dir, file), text)
    }
    const pk = (...args: string[]) => execFileSync(join(PKFORTH, 'pkforth'), ['--target', target, ...args], { cwd: dir })
    pk('--playground', ...options, 'main.fs', '-o', 'main.asm')
    pk('main.asm', '-o', 'main.bin')
    const run = spawnSync(join(PKFORTH, 'tools', SIMS[target] ?? `${target}sim`), ['--keys', keys, 'main.bin'], { cwd: dir, encoding: 'latin1' })
    return {
      asm: lines(readFileSync(join(dir, 'main.asm'), 'utf8')),
      bin: new Uint8Array(readFileSync(join(dir, 'main.bin'))),
      output: lines(run.stdout),
      cycles: Number(/states=(\d+)/.exec(run.stderr)![1]),
    }
  } finally {
    rmSync(dir, { recursive: true })
  }
}

/** run a program to its end in slices of so many cycles, its input given before the start */
export async function runSliced(target: Target, bin: Uint8Array, keys: string, slice: number) {
  const { factory, module } = await program<SimModule>(`${target}sim`)
  const sim = await Simulator.load(factory, module, bin)
  for (const c of keys) sim.key(c.charCodeAt(0))
  let output = ''
  for (;;) {
    const why = sim.run(slice)
    output += Buffer.from(sim.output()).toString('latin1')
    if (why === Stop.Returned || why === Stop.Error || why === Stop.Input) return { why, output, cycles: sim.cycles, sim }
  }
}
