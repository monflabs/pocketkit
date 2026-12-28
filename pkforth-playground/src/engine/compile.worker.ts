import { Compiler } from './compiler'
import { loadProgram } from './load'
import type { CompileRequest } from './messages'

type Program = ConstructorParameters<typeof Compiler>[0] extends (o: object) => Promise<infer T> ? T : never

const compiler = loadProgram<Program>('pkforth').then((p) => new Compiler(p.factory, p.module))

self.onmessage = async (e: MessageEvent<CompileRequest>) => {
  try {
    self.postMessage(await (await compiler).compile(e.data))
  } catch (err) {
    const messages = [`the compiler could not start: ${err instanceof Error ? err.message : String(err)}`]
    self.postMessage({ id: e.data.id, ok: false, asm: '', bin: new Uint8Array(), messages, ms: 0 })
  }
}
