// The text of the console: what a program's bytes look like. LF ends a line, FF clears, BS moves
// left (a character printed there replaces the old one), CR goes to the start of the line.

export class ConsoleText {
  private lines: string[] = []
  private size = 0
  private line: string[] = []
  private col = 0

  constructor(private max = 200_000) {}

  write(bytes: Uint8Array) {
    for (const b of bytes) {
      if (b === 10) this.newline()
      else if (b === 12) this.clear()
      else if (b === 8) this.col = Math.max(0, this.col - 1)
      else if (b === 13) this.col = 0
      else if (b >= 32) {
        this.line[this.col++] = String.fromCharCode(b)
        if (this.line.length >= 4096) this.newline(false)
      }
    }
  }

  private newline(real = true) {
    const text = this.line.join('') + (real ? '\n' : '')
    this.lines.push(text)
    this.size += text.length
    this.line = []
    this.col = 0
    if (this.size > this.max * 1.25) {
      let n = 0
      while (this.size > this.max) this.size -= this.lines[n++].length
      this.lines.splice(0, n)
    }
  }

  clear() {
    this.lines = []
    this.size = 0
    this.line = []
    this.col = 0
  }

  toString() {
    return this.lines.join('') + this.line.join('')
  }
}
