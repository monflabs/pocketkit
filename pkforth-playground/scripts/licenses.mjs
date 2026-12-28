// The licences of what the page is made of, for its About box: public/licenses/programs.txt.
// Those of the npm packages in the JavaScript are written by Vite (build.license).
//
//     node scripts/licenses.mjs
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'

const ROOT = join(import.meta.dirname, '..')
const read = (path) => {
  const file = join(ROOT, path)
  if (!existsSync(file)) {
    console.error(`licenses: no ${path}${path.startsWith('public/wasm/') ? ' (npm run wasm)' : ''}`)
    process.exit(1)
  }
  return readFileSync(file, 'utf8').replaceAll('\r\n', '\n')
}
const between = (text, from, to) => {
  const start = text.indexOf(from)
  const end = text.indexOf(to, start)
  if (start < 0 || end < 0) throw new Error(`licenses: "${from}" ... "${to}" not found`)
  return text.slice(start, end)
}

const MUSASHI = '../pkforth/tools/ext/musashi'
const PARTS = [
  ['pkforth, its simulators, and this playground', read('../pkforth/LICENSE.txt')],
  ['Musashi, the 68000 of the m68k simulator, by Karl Stenerud', between(read(`${MUSASHI}/readme.txt`), 'Copyright ©', 'AVAILABILITY:')],
  ['SoftFloat, in Musashi, by John R. Hauser', between(read(`${MUSASHI}/softfloat/softfloat.c`), 'This C source file', '====')],
  [
    "The instructions of the lh5801 simulator, from MAME's LH5801 core, by Peter Trauner",
    read('../pkforth/tools/ext/mame-lh5801/BSD-3-Clause.txt').replace('<YEAR> <COPYRIGHT HOLDER>', 'Peter Trauner'),
  ],
  ['Emscripten, which compiled them to WebAssembly', read('public/wasm/licenses/emscripten.txt')],
  ['musl, the C library in them', read('public/wasm/licenses/musl.txt')],
  ["shadcn/ui, the page's buttons, menus, tabs and dialogs", read('licenses/shadcn-ui.txt')],
  ['Tailwind CSS, in the style sheet', read('node_modules/tailwindcss/LICENSE')],
  ['tw-animate-css, in the style sheet', read('node_modules/tw-animate-css/LICENSE')],
]

mkdirSync(join(ROOT, 'public/licenses'), { recursive: true })
const line = '='.repeat(80)
writeFileSync(join(ROOT, 'public/licenses/programs.txt'), PARTS.map(([name, text]) => `${line}\n${name}\n${line}\n\n${text.trim()}\n`).join('\n\n'))
console.log(`licenses: ${PARTS.length} parts`)
