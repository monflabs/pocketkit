import { readFileSync } from 'node:fs'
import { join } from 'node:path'
import { beforeAll, describe, expect, it } from 'vitest'
import { Compiler } from '../../src/engine/compiler'
import { ConsoleText } from '../../src/engine/console'
import { TARGETS, type Target } from '../../src/engine/messages'
import { Stop } from '../../src/engine/simulator'
import { native, program, runSliced } from './native'

const BENCH = join(import.meta.dirname, '../../../pkforth/tests/bench')
const bench = (name: string) => readFileSync(join(BENCH, `${name}.fs`), 'utf8') + '\n: MAIN BENCH . ;\n'

const PROGRAMS: Record<string, { source: string; keys?: string; options?: string[] }> = {
  hello: { source: ': MAIN ." Hello" CR ;' },
  floats: { source: ': MAIN 2E 3E F/ F. ;' },
  f64: { source: ': MAIN 2E 3E F/ F. ;', options: ['--float', 'f64'] },
  throw: { source: ': T 5 THROW ; : MAIN [\'] T CATCH . ;' },
  accept: { source: 'CREATE B 20 ALLOT : MAIN B 20 ACCEPT . B 5 TYPE KEY . KEY? . INKEY . ;', keys: 'Bobx\bby\rA' },
  bubble: { source: bench('bubble') },
  fib: { source: bench('fib') },
  nqueens: { source: bench('nqueens') },
  sieve: { source: bench('sieve'), options: ['--size'] },
}

let compiler: Compiler
beforeAll(async () => {
  const { factory, module } = await program<never>('pkforth')
  compiler = new Compiler(factory, module)
})

const compile = (source: string, options: string[] = [], files = {}, target: Target = 'z80') =>
  compiler.compile({ id: 1, target, options, files: { 'main.fs': source, ...files } })

describe.each(TARGETS)('the same as the native tools: %s', (target) => {
  for (const [name, { source, keys = '', options = [] }] of Object.entries(PROGRAMS))
    it(name, async () => {
      const want = native(target, source, options, keys)
      const got = await compile(source, options, {}, target)
      expect(got.messages).toEqual([])
      expect(got.asm).toBe(want.asm)
      expect(got.bin).toEqual(want.bin)
      for (const slice of [100, 10007, 1e9]) {
        const run = await runSliced(target, got.bin, keys, slice)
        expect([run.why, run.output, run.cycles]).toEqual([Stop.Returned, want.output, want.cycles])
      }
    })
})

describe('compiling', () => {
  it('gives errors with their place', async () => {
    const r = await compile(': MAIN\n  FOO ;')
    expect(r.ok).toBe(false)
    expect(r.messages[0]).toMatch(/^main\.fs:2:3: error: undefined word FOO/)
  })
  it('includes other files', async () => {
    const r = await compile('INCLUDE lib/a.fs\n: MAIN A . ;', [], { 'lib/a.fs': 'INCLUDE b\n: A B 1+ ;', 'lib/b.fs': ': B 41 ;' })
    expect(r.messages).toEqual([])
    expect((await runSliced('z80', r.bin, '', 1e6)).output).toBe('42 ')
  })
  it('names the file of an error in an included one', async () => {
    const r = await compile('INCLUDE a.fs\n: MAIN ;', [], { 'a.fs': '\n: A BAR ;' })
    expect(r.messages[0]).toMatch(/a\.fs:2:5: error: undefined word BAR/)
  })
  it('refuses a URL', async () => {
    const r = await compile('INCLUDE https://example.com/a.fs\n: MAIN ;')
    expect(r.messages.join()).toContain('not possible in the playground')
  })
  it('starts afresh each time', async () => {
    await compile(': FOO 1 ; : MAIN FOO . ;')
    expect((await compile(': MAIN FOO ;')).ok).toBe(false)
  })
})

describe('running', () => {
  it.each(TARGETS)('waits for a key, and goes on when it comes: %s', async (target) => {
    const { bin } = await compile(': MAIN KEY EMIT KEY EMIT ;', [], {}, target)
    const run = await runSliced(target, bin, 'A', 1e6)
    expect([run.why, run.output]).toEqual([Stop.Input, 'A'])
    run.sim.key(66)
    expect(run.sim.run(1e6)).toBe(Stop.Returned)
    expect(Buffer.from(run.sim.output()).toString()).toBe('B')
  })
  it.each(TARGETS)('stops when its output buffer is full, and loses nothing: %s', async (target) => {
    const { bin } = await compile(': MAIN 20000 0 DO I 7 .R LOOP ;', [], {}, target)
    const run = await runSliced(target, bin, '', 1e9)
    expect(run.output.length).toBe(140000)
  })
  it('reports a HALT', async () => {
    const run = await runSliced('z80', new Uint8Array([0, 0x76]), '', 1000)
    expect([run.why, run.sim.message]).toEqual([Stop.Error, 'HALT at 0101h'])
  })
})

describe('the console', () => {
  const show = (s: string, max?: number) => {
    const c = new ConsoleText(max)
    c.write(new TextEncoder().encode(s))
    return c.toString()
  }
  it('erases, clears and overwrites', () => {
    expect(show('ab\b \bc\nx')).toBe('ac\nx')
    expect(show('old\n\fnew')).toBe('new')
    expect(show('abc\rX')).toBe('Xbc')
  })
  it('keeps the latest output only', () => {
    const s = show('0123456789\n'.repeat(1000) + 'end', 1000)
    expect(s.length).toBeLessThan(1300)
    expect(s.endsWith('0123456789\nend')).toBe(true)
  })
})
