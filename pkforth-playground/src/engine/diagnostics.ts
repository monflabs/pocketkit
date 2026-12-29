// pkforth's messages, file:line:col: error: message, taken apart. Those of the assembly in a CODE
// word have no column: they get 1.
export interface Diagnostic {
  file: string
  line: number // from 1
  col: number // from 1
  severity: 'error' | 'warning'
  message: string
}

export function parseDiagnostic(line: string): Diagnostic | null {
  const m = /^(.+?):(\d+):(?:(\d+):)? (?:(error|warning): )?(.*)$/.exec(line)
  if (!m) return null
  return { file: m[1], line: +m[2], col: +(m[3] ?? 1), severity: m[4] === 'warning' ? 'warning' : 'error', message: m[5] }
}
