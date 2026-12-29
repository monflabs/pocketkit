// The messages between the page and its two workers. Each has the id of its compile or run:
// the page ignores those of a compile or a run that another has replaced.

/** pkforth's plain machines: --target NAME, run by public/wasm/NAMEsim */
export const TARGETS = ['z80', 'ez80', 'm68k', 'lh5801', '6502', '6809', '8086', 'hd61700'] as const
export type Target = (typeof TARGETS)[number]
export const TARGET_NAMES: Record<Target, string> = {
  z80: 'Z80', ez80: 'eZ80', m68k: '68000', lh5801: 'LH5801', '6502': '6502', '6809': '6809', '8086': '8086', hd61700: 'HD61700',
}

export interface CompileRequest {
  id: number
  target: Target
  options: string[] // pkforth's options, besides --target and --playground
  files: Record<string, string> // by path; main.fs is compiled
}

export interface CompileResult {
  id: number
  ok: boolean
  asm: string
  bin: Uint8Array<ArrayBuffer>
  messages: string[] // what pkforth said: file:line:col: error: message
  ms: number
}

export type ToRunWorker =
  | { type: 'run'; id: number; target: Target; bin: Uint8Array<ArrayBuffer> }
  | { type: 'keys'; id: number; bytes: number[] }
  | { type: 'stop'; id: number }
  | { type: 'ack'; id: number } // the page has taken an output

export type HowEnded = 'returned' | 'stopped' | 'error'

export type FromRunWorker =
  | { type: 'output'; id: number; bytes: Uint8Array<ArrayBuffer> }
  | { type: 'waiting'; id: number; cycles: number }
  | { type: 'progress'; id: number; cycles: number }
  | { type: 'ended'; id: number; how: HowEnded; message: string; cycles: number; ms: number }
