// The text of the console: what a program's bytes look like, and the page's own messages between
// them. LF ends a line, FF clears, BS moves left (a character printed there replaces the old
// one), CR goes to the start of the line.

/** output: from the program; error: from the compiler or the simulator; note: from the page */
export type Kind = 'output' | 'error' | 'note'
export interface Block {
  kind: Kind
  text: string
}

export class ConsoleText {
  private lines: Block[] = []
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
        while (this.line.length < this.col) this.line.push(' ')
        this.line[this.col++] = String.fromCharCode(b)
        if (this.line.length >= 4096) this.newline(false)
      }
    }
  }

  /** a line that the program did not print */
  message(kind: Kind, text: string) {
    if (this.line.length) this.newline()
    this.push({ kind, text: text + '\n' })
  }

  private newline(real = true) {
    this.push({ kind: 'output', text: this.line.join('') + (real ? '\n' : '') })
    this.line = []
    this.col = 0
  }

  private push(line: Block) {
    this.lines.push(line)
    this.size += line.text.length
    if (this.size > this.max * 1.25) {
      let n = 0
      while (this.size > this.max) this.size -= this.lines[n++].text.length
      this.lines.splice(0, n)
    }
  }

  clear() {
    this.lines = []
    this.size = 0
    this.line = []
    this.col = 0
  }

  /** the ended lines, those of the same kind that follow each other together */
  blocks(): Block[] {
    const blocks: { kind: Kind; texts: string[] }[] = []
    for (const { kind, text } of this.lines) {
      const last = blocks.at(-1)
      // each message is a block of its own: an error is a link to its place
      if (last?.kind === kind && kind === 'output') last.texts.push(text)
      else blocks.push({ kind, texts: [text] })
    }
    return blocks.map(({ kind, texts }) => ({ kind, text: texts.join('') }))
  }

  /** the line being printed, around the cursor */
  current() {
    const text = this.line.join('')
    return { before: text.slice(0, this.col), at: text[this.col] ?? '', after: text.slice(this.col + 1) }
  }

  toString() {
    return this.lines.map((l) => l.text).join('') + this.line.join('')
  }
}
