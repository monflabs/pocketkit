// The library of snippets, for the page: lists it in public/snippets.json, and copies each
// snippet to public/snippets/ under the name it has in the page's address.
//
//     node scripts/manifest.mjs
//
// A folder "NN - Name" with a main.fs is a snippet; one with other folders holds snippets. Each
// can have a README.md. snippet.json can give the name to show, when a folder cannot have it, and
// for a snippet its targets, when it is not for all, and its options. Names that start with _ or .
// are left out: _expect.txt is what the tests want a snippet to print, _expect.TARGET.txt the same
// for one target, and testKeys in snippet.json what they type.
import { cpSync, existsSync, mkdirSync, readdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs'
import { basename, dirname, join } from 'node:path'

const ROOT = join(import.meta.dirname, '..')
const FROM = join(ROOT, 'snippets')
const TO = join(ROOT, 'public/snippets')
const urls = new Map([['scratchpad', 'the scratchpad']])

const shown = (name) => !/^[_.]/.test(name) && name !== 'snippet.json'

function fail(message) {
  console.error(`manifest: ${message}`)
  process.exit(1)
}

function forthFiles(path, prefix = '') {
  return readdirSync(join(FROM, path, prefix), { withFileTypes: true }).filter((e) => shown(e.name)).flatMap((e) => {
    if (e.isDirectory()) return forthFiles(path, `${prefix}${e.name}/`)
    return e.name.endsWith('.fs') ? [prefix + e.name] : []
  })
}

function node(path) {
  if (/[<>:"|?*\\]|[. ]$/.test(basename(path))) fail(`${path}: Windows does not take this name; use "name" in snippet.json`)
  const file = join(FROM, path, 'snippet.json')
  const info = existsSync(file) ? JSON.parse(readFileSync(file, 'utf8')) : {}
  const name = info.name ?? basename(path).replace(/^\d+ - /, '')
  const url = name.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '')
  if (!url) fail(`${path}: a name needs a letter or a digit`)
  if (urls.has(url)) fail(`${path} and ${urls.get(url)} have the same address: ${url}`)
  urls.set(url, path)
  const has = (file) => existsSync(join(FROM, path, file))
  const n = { name, url, path }
  if (has('README.md')) n.readme = true
  if (has('main.fs')) {
    n.files = ['main.fs', ...forthFiles(path).filter((f) => f !== 'main.fs').sort()]
    if (info.targets) n.targets = info.targets
    if (info.options) n.options = info.options
  } else {
    n.children = nodes(path)
    if (!n.children.length && !n.readme) fail(`${path}: neither a main.fs, nor snippets, nor a README.md`)
    if (!n.children.length) delete n.children
  }
  for (const file of [...(n.files ?? []), ...(n.readme ? ['README.md'] : [])]) {
    mkdirSync(dirname(join(TO, url, file)), { recursive: true })
    cpSync(join(FROM, path, file), join(TO, url, file))
  }
  return n
}

function nodes(path) {
  return readdirSync(join(FROM, path), { withFileTypes: true })
    .filter((e) => e.isDirectory() && shown(e.name))
    .map((e) => e.name)
    .sort()
    .map((name) => node(join(path, name).replaceAll('\\', '/')))
}

rmSync(TO, { recursive: true, force: true })
mkdirSync(TO, { recursive: true })
const manifest = { version: 1, nodes: nodes('') }
writeFileSync(join(ROOT, 'public/snippets.json'), JSON.stringify(manifest, null, 1) + '\n')
console.log(`snippets: ${urls.size - 1} entries`)
