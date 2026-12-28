// The bare page of the first milestone: a program, its assembly and its console, for one of the seven targets.
// The React page replaces it; what it calls in engine/ stays.
import { ConsoleText } from './engine/console'
import { CompileController, RunController } from './engine/controller'
import { TARGETS, type Target } from './engine/messages'

const $ = <T extends HTMLElement>(id: string) => document.getElementById(id) as T
const source = $<HTMLTextAreaElement>('source')
const out = $('console')
const text = new ConsoleText()
const target = $<HTMLSelectElement>('target')
for (const t of TARGETS) target.add(new Option(t))
let compiled: Target = 'z80'

source.value = `CREATE NAME 20 ALLOT

: MAIN
  ." What is your name? " NAME 20 ACCEPT CR
  ." Hello " NAME SWAP TYPE ." !" CR
  ." Press a key: " KEY DUP EMIT ."  is " . CR ;
`

let painting = false
function paint() {
  if (painting) return
  painting = true
  requestAnimationFrame(() => {
    painting = false
    out.textContent = text.toString()
    out.scrollTop = out.scrollHeight
  })
}

const runner = new RunController({
  output(bytes) {
    text.write(bytes)
    paint()
  },
  state: (state, cycles) => ($('status').textContent = `${state === 'waiting' ? 'Waiting for input' : 'Running'}, ${cycles} cycles`),
  ended: (how, message, cycles, ms) =>
    ($('status').textContent = `${how}${message ? `: ${message}` : ''}, ${cycles} cycles, ${ms.toFixed(0)} ms`),
})

const compiler = new CompileController((r) => {
  $('asm').textContent = r.asm
  text.clear()
  if (r.ok) {
    runner.run(compiled, r.bin)
    out.focus()
  } else {
    text.write(new TextEncoder().encode(r.messages.join('\n')))
    $('status').textContent = `does not compile, ${r.ms.toFixed(0)} ms`
  }
  $('asm').dataset.ms = r.ms.toFixed(1)
  paint()
})

$('run').onclick = () => {
  $('status').textContent = 'Compiling'
  compiled = target.value as Target
  compiler.compile({ target: compiled, options: [], files: { 'main.fs': source.value } })
}

$('stop').onclick = () => {
  if (compiler.stop()) $('status').textContent = 'stopped while compiling'
  runner.stop()
}

out.onkeydown = (e) => {
  if (e.ctrlKey || e.metaKey || e.altKey) return
  const code = e.key === 'Enter' ? 13 : e.key === 'Backspace' ? 8 : e.key.length === 1 ? e.key.charCodeAt(0) : 0
  if (!code || code > 255) return
  e.preventDefault()
  runner.keys([code])
}
