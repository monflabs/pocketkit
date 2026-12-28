// The WebAssembly programs of public/wasm/, from the page's own site.
import type { Factory } from './compiler'

export async function loadProgram<T>(name: string): Promise<{ factory: Factory<T>; module: WebAssembly.Module }> {
  const base = `${self.location.origin}${import.meta.env.BASE_URL}wasm/${name}`
  const [js, module] = await Promise.all([
    import(/* @vite-ignore */ `${base}.mjs`) as Promise<{ default: Factory<T> }>,
    WebAssembly.compileStreaming(fetch(`${base}.wasm`)),
  ])
  return { factory: js.default, module }
}
