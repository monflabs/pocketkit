// The whole site, as GitHub Pages publishes it: the documentation, and the built page (npm run
// build) in its playground/ folder.
//
//     node scripts/site.mjs                       makes _site/pocketkit/
//     python3 -m http.server --directory _site    then http://localhost:8000/pocketkit/
import { cpSync, existsSync, rmSync } from 'node:fs'
import { basename, join } from 'node:path'

const ROOT = join(import.meta.dirname, '..')
const SITE = join(ROOT, '_site')
const DOCS = join(ROOT, '../docs')
const fail = (message) => {
  console.error(`site: ${message}`)
  process.exit(1)
}

if (!existsSync(join(ROOT, 'dist/index.html'))) fail('no dist/: npm run build')
if (existsSync(join(DOCS, 'playground'))) fail('docs/playground would hide the page')
rmSync(SITE, { recursive: true, force: true })
cpSync(DOCS, join(SITE, 'pocketkit'), { recursive: true, filter: (path) => !['__pycache__', '.DS_Store'].includes(basename(path)) })
cpSync(join(ROOT, 'dist'), join(SITE, 'pocketkit/playground'), { recursive: true })
console.log('site: _site/pocketkit/')
