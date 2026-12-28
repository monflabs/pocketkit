// pkforth as WebAssembly. It is a command that runs once and exits, so each call of it gets an
// instance of its own, made from a module that is compiled once.
import type { CompileRequest, CompileResult } from './messages'

interface Pkforth {
  callMain(args: string[]): number
  FS: {
    mkdirTree(path: string): void
    chdir(path: string): void
    writeFile(path: string, data: string): void
    readFile(path: string): Uint8Array<ArrayBuffer>
    readFile(path: string, options: { encoding: 'utf8' }): string
  }
}

/** the default export of a .mjs that Emscripten writes */
export type Factory<T> = (options: object) => Promise<T>

/** makes an instance of the program from its compiled module */
export function instance<T>(factory: Factory<T>, module: WebAssembly.Module, options: object = {}): Promise<T> {
  return factory({
    ...options,
    instantiateWasm(imports: WebAssembly.Imports, done: (i: WebAssembly.Instance, m: WebAssembly.Module) => void) {
      void WebAssembly.instantiate(module, imports).then((i) => done(i, module))
      return {}
    },
  })
}

const DIR = '/src'

export class Compiler {
  constructor(
    private factory: Factory<Pkforth>,
    private module: WebAssembly.Module,
  ) {}

  private async call(args: string[], files: Record<string, string>, messages: string[]): Promise<Pkforth | null> {
    const say = (line: string) => messages.push(line)
    const pk = await instance(this.factory, this.module, { print: say, printErr: say })
    pk.FS.mkdirTree(DIR)
    pk.FS.chdir(DIR)
    for (const [path, text] of Object.entries(files)) {
      const slash = path.lastIndexOf('/')
      if (slash > 0) pk.FS.mkdirTree(`${DIR}/${path.slice(0, slash)}`)
      pk.FS.writeFile(`${DIR}/${path}`, text)
    }
    try {
      return pk.callMain(args) === 0 ? pk : null
    } catch (e) {
      messages.push(`pkforth stopped: ${e instanceof Error ? e.message : String(e)}`)
      return null
    }
  }

  /** main.fs to its assembly, then the assembly to the program's bytes */
  async compile({ id, target, options, files }: CompileRequest): Promise<CompileResult> {
    const start = performance.now()
    const messages: string[] = []
    let asm = ''
    let bin = new Uint8Array()
    const first = await this.call(['--target', target, '--playground', ...options, 'main.fs', '-o', 'main.asm'], files, messages)
    if (first) {
      asm = first.FS.readFile('main.asm', { encoding: 'utf8' })
      const second = await this.call(['--target', target, 'main.asm', '-o', 'main.bin'], { 'main.asm': asm }, messages)
      if (second) bin = second.FS.readFile('main.bin').slice()
    }
    return { id, ok: bin.length > 0, asm, bin, messages, ms: performance.now() - start }
  }
}
