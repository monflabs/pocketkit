// The colours of the assembly: one tokenizer for the eight syntaxes, with the registers of each
// processor and the characters that its numbers start with.
import { StreamLanguage, type StreamParser, type StringStream } from '@codemirror/language'
import type { Target } from '../engine/messages'

const words = (s: string) => new Set(s.split(' '))

const Z80 = 'a b c d e h l i r af bc de hl ix iy sp ixh ixl iyh iyl mb nz z nc po pe p m'
const REGISTERS: Record<Target, Set<string>> = {
  z80: words(Z80),
  ez80: words(Z80),
  m68k: words('d0 d1 d2 d3 d4 d5 d6 d7 a0 a1 a2 a3 a4 a5 a6 a7 sp pc sr ccr usp'),
  lh5801: words('a x y u s p xh xl yh yl uh ul'),
  '6502': words('a x y'),
  '6809': words('a b d x y u s pc pcr dp cc'),
  '8086': words('ax bx cx dx si di bp sp al ah bl bh cl ch dl dh cs ds es ss byte word dword short near far'),
  hd61700: words('ix iy iz us ss ky pc sx sy sz pd pe ua ia ie ib tm c z nz nc lz uz nlz'),
}

const DIRECTIVES = words(
  'org equ defb defw defs defm defl db dw dw24 ds dl dc.b dc.w dc.l ds.b ds.w ds.l even section bits cpu align times resb resw end start fcb fcc fdb rmb setdp',
)

export interface AsmState {
  mnemonic: boolean // the line's instruction has been seen
}

export const asmStart = (): AsmState => ({ mnemonic: false })

export function asmToken(stream: StringStream, state: AsmState, target: Target): string | null {
  if (stream.sol()) state.mnemonic = false
  if (stream.eatSpace()) return null
  const start = stream.column() === 0
  if (stream.peek() === ';' || (start && stream.peek() === '*')) {
    stream.skipToEnd()
    return 'comment'
  }
  if (stream.match(/^"[^"]*"?/) || stream.match(/^'([^']|'')'/)) return 'string'
  if (target === 'hd61700' && stream.match(/^\$(\d+|[a-z]{2}\b)/i)) return 'variableName.special'
  if (stream.match(/^(&H[0-9a-f]+|\$[0-9a-f]+|%[01]+|0x[0-9a-f]+|\d[0-9a-f]*h\b|\d+)/i)) return 'number'
  const word = stream.match(/^\.?[a-z_][\w.$]*/i) as RegExpMatchArray | null
  if (!word) {
    stream.next()
    return null
  }
  const name = word[0].toLowerCase()
  if (start && !name.startsWith('.')) {
    stream.eat(':')
    return 'labelName'
  }
  if (!state.mnemonic) {
    if (stream.eat(':')) return 'labelName'
    state.mnemonic = true
    return name.startsWith('.') || DIRECTIVES.has(name) ? 'meta' : 'keyword'
  }
  if (DIRECTIVES.has(name)) return 'meta'
  return REGISTERS[target].has(name) ? 'variableName.special' : null
}

export function asm(target: Target) {
  const parser: StreamParser<AsmState> = {
    name: `asm-${target}`,
    startState: asmStart,
    token: (stream, state) => asmToken(stream, state, target),
    languageData: { commentTokens: { line: ';' } },
  }
  return StreamLanguage.define(parser)
}
