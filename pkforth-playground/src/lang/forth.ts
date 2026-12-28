// The colours of pkforth's Forth. A word is anything between spaces, in any case.
import { StreamLanguage, type StreamParser } from '@codemirror/language'
import type { Target } from '../engine/messages'
import { asmStart, asmToken, type AsmState } from './asm'

const words = (s: string) => new Set(s.split(' '))

/** the word that follows is a name being defined */
const DEFINING = words(': CONSTANT 2CONSTANT VARIABLE 2VARIABLE CREATE VALUE DEFER BUFFER: FCONSTANT FVARIABLE')
/** the word that follows is a name, a character or a file */
const PARSING = words("' ['] TO IS CHAR [CHAR] POSTPONE [COMPILE] ACTION-OF INCLUDE [DEFINED] [UNDEFINED]")
const CONTROL = words(
  '; IF ELSE THEN BEGIN UNTIL WHILE REPEAT AGAIN DO ?DO LOOP +LOOP LEAVE UNLOOP EXIT CASE OF ENDOF ENDCASE ' +
    'RECURSE DOES> :NONAME IMMEDIATE [ ] LITERAL 2LITERAL CATCH THROW I J K',
)
const CONDITIONAL = words('[IF] [ELSE] [THEN]')
const STRINGS = words('." S" C" ABORT"')
const NUMBER = /^([+-]?\d+|\$-?[0-9A-F]+|#-?\d+|%-?[01]+|[+-]?\d+\.|[+-]?\d+(\.\d*)?E[+-]?\d*|'.')$/i

interface ForthState {
  next: 'name' | 'word' | null // what the word before asks for
  string: boolean
  comment: boolean // in ( ... ), which may go over several lines
  asm: AsmState | null // in CODE ... END-CODE
}

export function forth(target: Target) {
  const parser: StreamParser<ForthState> = {
    name: 'forth',
    startState: () => ({ next: null, string: false, comment: false, asm: null }),
    copyState: (s) => ({ ...s, asm: s.asm && { ...s.asm } }),
    token(stream, state) {
      if (state.string) {
        // a string ends at its quote, or with its line
        while (!stream.eol()) if (stream.next() === '"') break
        state.string = false
        return 'string'
      }
      if (state.comment) {
        while (!stream.eol()) if (stream.next() === ')') { state.comment = false; break }
        return 'comment'
      }
      if (stream.eatSpace()) return null
      if (state.asm) {
        if (stream.match(/^END-CODE(?=\s|$)/i)) {
          state.asm = null
          return 'controlKeyword'
        }
        if (stream.match(/^\([^)]*\)/) && !state.asm.mnemonic) return 'comment' // CODE ( a -- b )
        return asmToken(stream, state.asm, target)
      }
      stream.eatWhile(/\S/)
      const word = stream.current().toUpperCase()
      const next = state.next
      state.next = null
      if (next) return next === 'name' ? 'variableName.definition' : null
      if (word === '\\') {
        stream.skipToEnd()
        return 'comment'
      }
      if (word === '(' || word === '.(') {
        state.comment = true
        return 'comment'
      }
      if (STRINGS.has(word)) {
        state.string = !stream.eol()
        return 'string'
      }
      if (word === 'CODE') {
        state.asm = asmStart()
        return 'controlKeyword'
      }
      if (DEFINING.has(word)) {
        state.next = 'name'
        return 'controlKeyword'
      }
      if (PARSING.has(word)) {
        state.next = 'word'
        return 'controlKeyword'
      }
      if (CONTROL.has(word)) return 'controlKeyword'
      if (CONDITIONAL.has(word)) return 'meta'
      return NUMBER.test(word) ? 'number' : null
    },
    languageData: { commentTokens: { line: '\\' } },
  }
  return StreamLanguage.define(parser)
}
