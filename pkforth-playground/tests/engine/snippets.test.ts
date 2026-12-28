// Every snippet, on every target it is for: the native tools and the WebAssembly ones give the
// same assembly, program, output and cycles, and the output is the one expected (_expect.txt,
// or _expect.TARGET.txt where a target has its own).
import { execFileSync } from 'node:child_process'
import { existsSync, readFileSync } from 'node:fs'
import { join } from 'node:path'
import { beforeAll, describe, expect, it } from 'vitest'
import { isTarget, type SnippetNode } from '../../src/app/snippets'
import { Compiler } from '../../src/engine/compiler'
import { TARGETS, type Target } from '../../src/engine/messages'
import { Stop } from '../../src/engine/simulator'
import { native, program, runSliced } from './native'

const ROOT = join(import.meta.dirname, '../..')
execFileSync(process.execPath, [join(ROOT, 'scripts/manifest.mjs')])
const manifest = JSON.parse(readFileSync(join(ROOT, 'public/snippets.json'), 'utf8')) as { nodes: SnippetNode[] }

const all = (nodes: SnippetNode[]): SnippetNode[] => nodes.flatMap((n) => [n, ...all(n.children ?? [])])
const nodes = all(manifest.nodes)
const read = (n: SnippetNode, file: string) => readFileSync(join(ROOT, 'snippets', n.path, file), 'utf8')
const has = (n: SnippetNode, file: string) => existsSync(join(ROOT, 'snippets', n.path, file))

let compiler: Compiler
beforeAll(async () => {
  const { factory, module } = await program<never>('pkforth')
  compiler = new Compiler(factory, module)
})

describe.each(nodes.filter((n) => n.files))('$path', (n) => {
  const files = Object.fromEntries(n.files!.map((f) => [f, read(n, f)]))
  const keys: string = has(n, 'snippet.json') ? (JSON.parse(read(n, 'snippet.json')).testKeys ?? '') : ''
  const wanted = (t: Target) => read(n, has(n, `_expect.${t}.txt`) ? `_expect.${t}.txt` : '_expect.txt')
  const run = async (target: Target, options: string[]) => {
    const r = await compiler.compile({ id: 1, target, options, files })
    expect(r.messages).toEqual([])
    return { ...r, ...(await runSliced(target, r.bin, keys, 1e7)) }
  }

  it.each(n.targets ?? TARGETS)('%s', async (target) => {
    const options = n.options ?? []
    const want = native(target, files, options, keys)
    const got = await run(target, options)
    expect(got.output).toBe(wanted(target))
    expect(got.why).toBe(Stop.Returned)
    expect([got.asm, got.output, got.cycles]).toEqual([want.asm, want.output, want.cycles])
    expect(got.bin).toEqual(want.bin)
  })

  // the page's options change the code, not what a program prints
  it.each([['--size'], ['--no-opt'], ['--float', 'f32-stack'], ['--float', 'f64'], ['--float', 'f64-stack']].map((o) => [o.join(' '), o] as const))(
    'the same output with %s', async (_, options) => {
      for (const target of n.targets ?? TARGETS) {
        const got = await run(target, [...(n.options ?? []), ...options])
        expect([target, got.why, got.output]).toEqual([target, Stop.Returned, wanted(target)])
      }
    })
})

describe('the library', () => {
  it('has its 25 snippets, each with a README', () => {
    expect(nodes.filter((n) => n.files).length).toBe(25)
    expect(nodes.filter((n) => !n.readme).map((n) => n.path)).toEqual([])
  })
  it('names targets that exist', () => {
    for (const n of nodes) expect((n.targets ?? []).filter((t) => !isTarget(t))).toEqual([])
  })
  it('has only links to the documentation that lead somewhere', () => {
    for (const n of nodes)
      for (const [, page] of read(n, 'README.md').matchAll(/https:\/\/monflabs\.github\.io\/pocketkit\/#\/([^)#?]+)/g))
        expect(existsSync(join(ROOT, '../docs', `${page}.md`)), `${n.path}: ${page}`).toBe(true)
  })
})
