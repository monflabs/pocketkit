// The library of snippets: static files, listed in snippets.json (scripts/manifest.mjs).
import { TARGET_NAMES, TARGETS, type Target } from '../engine/messages'

export interface SnippetNode {
  name: string
  url: string // its name in the page's address
  path: string // its folder in the library's sources
  readme?: boolean
  files?: string[] // main.fs first; none for a folder of snippets
  targets?: Target[] // those it is for, when it is not for all
  options?: string[] // options of pkforth it needs
  children?: SnippetNode[]
}

export const SCRATCHPAD: SnippetNode = { name: 'Scratchpad', url: 'scratchpad', path: '', files: ['main.fs'] }

const get = async (path: string) => {
  const r = await fetch(import.meta.env.BASE_URL + path.split('/').map(encodeURIComponent).join('/'))
  if (!r.ok) throw new Error(`${path}: ${r.status}`)
  return r
}

export async function loadLibrary(): Promise<SnippetNode[]> {
  return ((await (await get('snippets.json')).json()) as { nodes: SnippetNode[] }).nodes
}

export async function loadSnippet(node: SnippetNode): Promise<{ files: Record<string, string>; readme: string }> {
  const text = async (name: string) => (await get(`snippets/${node.url}/${name}`)).text()
  const names = node.files ?? []
  const [readme, ...texts] = await Promise.all([node.readme ? text('README.md') : '', ...names.map(text)])
  return { readme, files: Object.fromEntries(names.map((n, i) => [n, texts[i]])) }
}

export function find(nodes: SnippetNode[], url: string): SnippetNode | undefined {
  for (const n of nodes) {
    const found = n.url === url ? n : find(n.children ?? [], url)
    if (found) return found
  }
}

export const supports = (node: SnippetNode, target: Target) => !node.targets || node.targets.includes(target)
export const targetNames = (node: SnippetNode) => node.targets!.map((t) => TARGET_NAMES[t]).join(', ')
export const isTarget = (name: unknown): name is Target => TARGETS.includes(name as Target)
