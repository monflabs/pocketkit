// The scratchpad, then the library. The arrow keys move in it as in any tree: up and down,
// right to open a folder, left to close it.
import { ChevronRight, FileCode2, NotebookPen } from 'lucide-react'
import { useState, type KeyboardEvent } from 'react'
import { useSession } from '../app/session'
import { SCRATCHPAD, type SnippetNode } from '../app/snippets'
import { load, save } from '../app/storage'
import { cn } from '@/lib/utils'

interface Row {
  node: SnippetNode
  level: number
  open: boolean
  parent: SnippetNode | null
}

export function SnippetTree({ onOpen }: { onOpen: (node: SnippetNode) => void }) {
  const { library, node: current, dirty } = useSession()
  const [closed, setClosed] = useState(() => new Set(load<string[]>('closed', [])))
  const [focus, setFocus] = useState('')

  const toggle = (node: SnippetNode, open: boolean) => {
    const next = new Set(closed)
    if (open) next.delete(node.url)
    else next.add(node.url)
    setClosed(next)
    save('closed', [...next])
  }

  const rows: Row[] = []
  const add = (nodes: SnippetNode[], level: number, parent: SnippetNode | null) => {
    for (const node of nodes) {
      const open = !!node.children && !closed.has(node.url)
      rows.push({ node, level, open, parent })
      if (open) add(node.children!, level + 1, node)
    }
  }
  add([SCRATCHPAD, ...library], 1, null)
  const tabStop = [focus, current?.url].find((u) => rows.some((r) => r.node.url === u)) ?? rows[0].node.url

  const activate = ({ node, open }: Row) => {
    // a folder shows its README first, and closes when it is chosen again
    if (node.children) toggle(node, !open || (!!node.readme && node.url !== current?.url))
    if (node.files || node.readme) onOpen(node)
  }

  const onKeyDown = (e: KeyboardEvent, i: number) => {
    const row = rows[i]
    const go = (n: SnippetNode | null | undefined) => n && document.getElementById(`node-${n.url}`)?.focus()
    if (e.key === 'ArrowDown') go(rows[i + 1]?.node)
    else if (e.key === 'ArrowUp') go(rows[i - 1]?.node)
    else if (e.key === 'Home') go(rows[0].node)
    else if (e.key === 'End') go(rows.at(-1)!.node)
    else if (e.key === 'ArrowRight' && row.node.children) row.open ? go(row.node.children[0]) : toggle(row.node, true)
    else if (e.key === 'ArrowLeft') row.open ? toggle(row.node, false) : go(row.parent)
    else if (e.key === 'Enter' || e.key === ' ') activate(row)
    else return
    e.preventDefault()
  }

  return (
    <ul role="tree" aria-label="Snippets" className="h-full overflow-auto p-2 select-none">
      {rows.map((row, i) => {
        const { node, level, open } = row
        const selected = node.url === current?.url
        const Icon = node === SCRATCHPAD ? NotebookPen : FileCode2
        return (
          <li
            key={node.url}
            id={`node-${node.url}`}
            role="treeitem"
            aria-level={level}
            aria-selected={selected}
            aria-expanded={node.children ? open : undefined}
            tabIndex={node.url === tabStop ? 0 : -1}
            onFocus={() => setFocus(node.url)}
            onKeyDown={(e) => onKeyDown(e, i)}
            onClick={() => activate(row)}
            style={{ paddingLeft: `${(level - 1) * 1 + 0.5}rem` }}
            className={cn(
              'flex cursor-default items-center gap-1.5 rounded-md py-1 pr-2 outline-none hover:bg-accent focus-visible:ring-2 focus-visible:ring-ring',
              selected && 'bg-accent font-medium',
            )}
          >
            {node.children ? (
              <ChevronRight
                className={cn('size-4 shrink-0 text-muted-foreground transition-transform', open && 'rotate-90')}
                onClick={(e) => {
                  e.stopPropagation()
                  toggle(node, !open)
                }}
              />
            ) : (
              <Icon className="size-4 shrink-0 text-muted-foreground" />
            )}
            <span className="truncate" title={node.name}>{node.name}</span>
            {selected && dirty && <span className="ml-auto size-2 shrink-0 rounded-full bg-primary" role="img" aria-label="edited" />}
          </li>
        )
      })}
    </ul>
  )
}
