// The parts of the page that need no browser.
import { tagHighlighter, tags as t, highlightTree } from '@lezer/highlight'
import type { StreamLanguage } from '@codemirror/language'
import { describe, expect, it } from 'vitest'
import { difference } from '../../src/components/difference'
import { ConsoleText } from '../../src/engine/console'
import { parseDiagnostic } from '../../src/engine/diagnostics'
import { TARGETS, type Target } from '../../src/engine/messages'
import { asm } from '../../src/lang/asm'
import { forth } from '../../src/lang/forth'

const names = tagHighlighter([
  { tag: t.comment, class: 'comment' },
  { tag: t.controlKeyword, class: 'control' },
  { tag: t.keyword, class: 'keyword' },
  { tag: t.definition(t.variableName), class: 'name' },
  { tag: t.labelName, class: 'label' },
  { tag: t.string, class: 'string' },
  { tag: t.number, class: 'number' },
  { tag: t.special(t.variableName), class: 'register' },
  { tag: t.meta, class: 'meta' },
])

function colours(language: StreamLanguage<unknown>, text: string) {
  const found: string[] = []
  highlightTree(language.parser.parse(text), names, (from, to, name) => found.push(`${name}:${text.slice(from, to).trim()}`))
  return found
}
const inForth = (text: string, target: Target = 'z80') => colours(forth(target) as StreamLanguage<unknown>, text)
const inAsm = (target: Target, text: string) => colours(asm(target) as StreamLanguage<unknown>, text)

describe('the colours of Forth', () => {
  it('a definition', () => {
    expect(inForth(': sq ( n -- n ) dup * ; \\ square')).toEqual(['control::', 'name:sq', 'comment:( n -- n )', 'control:;', 'comment:\\ square'])
  })
  it('strings end at the quote', () => {
    expect(inForth(': A ." x ; y" 1 ;')).toEqual(['control::', 'name:A', 'string:." x ; y"', 'number:1', 'control:;'])
  })
  it('numbers, and words that look like them', () => {
    expect(inForth("12 -5 $FF #9 %101 2E3 1.5E 3. 'a' 1+ 2DUP 2* E")).toEqual(
      ['12', '-5', '$FF', '#9', '%101', '2E3', '1.5E', '3.', "'a'"].map((n) => `number:${n}`),
    )
  })
  it('a name that looks like something else', () => {
    expect(inForth(": IF 1 ; ' ; [CHAR] ( 2")).toEqual(['control::', 'name:IF', 'number:1', 'control:;', "control:'", 'control:[CHAR]', 'number:2'])
  })
  it('a comment over two lines', () => {
    expect(inForth('( a\nb ) 1')).toEqual(['comment:( a', 'comment:b )', 'number:1'])
  })
  it('CODE is assembly until END-CODE', () => {
    expect(inForth('CODE ( n -- n )\n  add hl, 1 ; IF\nEND-CODE IF')).toEqual(
      ['control:CODE', 'comment:( n -- n )', 'keyword:add', 'register:hl', 'number:1', 'comment:; IF', 'control:END-CODE', 'control:IF'],
    )
  })
})

describe('the colours of the assembly', () => {
  const CASES: [Target, string, string[]][] = [
    ['z80', "x_1:    ld      a, 0FFh ; c", ['label:x_1:', 'keyword:ld', 'register:a', 'number:0FFh', 'comment:; c']],
    ['z80', "        ex      af, af'", ['keyword:ex', 'register:af', 'register:af']],
    ['ez80', 'b:      dw24    5', ['label:b:', 'meta:dw24', 'number:5']],
    ['m68k', "        move.l  #$1F,-(a6)", ['keyword:move.l', 'number:$1F', 'register:a6']],
    ['lh5801', '        LDI     XH,$EF', ['keyword:LDI', 'register:XH', 'number:$EF']],
    ['6502', 'zr0     = $02', ['label:zr0', 'number:$02']],
    ['6502', '        lda     zr0,x', ['keyword:lda', 'register:x']],
    ['8086', '        section .text', ['meta:section']],
    ['8086', '        mov     [rt_bsp],sp', ['keyword:mov', 'register:sp']],
    ['6809', '        ldd     $12,x', ['keyword:ldd', 'number:$12', 'register:x']],
    ['6809', '        fdb     100', ['meta:fdb', 'number:100']],
    ['hd61700', '        LDW     $2,(IX+$31)', ['keyword:LDW', 'register:$2', 'register:IX', 'register:$31']],
    ['hd61700', '        ORG     &H1000', ['meta:ORG', 'number:&H1000']],
  ]
  it.each(CASES)('%s: %s', (target, line, want) => expect(inAsm(target, line)).toEqual(want))
  it('ends on any text', () => {
    for (const target of TARGETS) expect(() => inAsm(target, '\'"$%&#@(\n\n  .\n:;\n"x')).not.toThrow()
  })
})

describe('the console', () => {
  const bytes = (s: string) => new TextEncoder().encode(s)
  it('keeps the messages apart from the output', () => {
    const c = new ConsoleText()
    c.write(bytes('a\nb\nc'))
    c.message('error', 'no')
    c.write(bytes('d'))
    expect(c.blocks()).toEqual([{ kind: 'output', text: 'a\nb\nc\n' }, { kind: 'error', text: 'no\n' }])
    expect(c.toString()).toBe('a\nb\nc\nno\nd')
  })
  it('knows where the cursor is', () => {
    const c = new ConsoleText()
    c.write(bytes('abc\b \b'))
    expect(c.current()).toEqual({ before: 'ab', at: ' ', after: '' })
  })
  it('keeps the latest output only', () => {
    const c = new ConsoleText(1000)
    for (let i = 0; i < 5000; i++) c.write(bytes(`line ${i}\n`))
    expect(c.toString().length).toBeLessThan(1300)
    expect(c.toString()).toMatch(/line 4999\n$/)
  })
})

it('a message of pkforth, taken apart', () => {
  expect(parseDiagnostic('lib/a.fs:12:3: error: undefined word FOO')).toEqual(
    { file: 'lib/a.fs', line: 12, col: 3, severity: 'error', message: 'undefined word FOO' })
  expect(parseDiagnostic('main.fs:2: error: undefined symbol: nowhere')).toEqual(
    { file: 'main.fs', line: 2, col: 1, severity: 'error', message: 'undefined symbol: nowhere' })
  expect(parseDiagnostic('pkforth: too many errors')).toBeNull()
})

it('the difference between two texts', () => {
  for (const [a, b] of [['', ''], ['abc', 'abc'], ['abc', 'axc'], ['aaa', 'aa'], ['', 'x'], ['ab', 'ba'], ['abab', 'ab']]) {
    const { from, to, insert } = difference(a, b)
    expect(a.slice(0, from) + insert + a.slice(to)).toBe(b)
  }
})
