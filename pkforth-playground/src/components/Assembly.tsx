// The assembly that pkforth made, read-only. Only what changed is replaced, so that the view
// stays where it was scrolled.
import { defaultKeymap } from '@codemirror/commands'
import { highlightSelectionMatches, searchKeymap } from '@codemirror/search'
import { Compartment, EditorState } from '@codemirror/state'
import { drawSelection, EditorView, keymap, lineNumbers } from '@codemirror/view'
import { useEffect, useRef } from 'react'
import { useSession } from '../app/session'
import { asm as asmLanguage } from '../lang/asm'
import { codeTheme } from '../lang/theme'
import { difference } from './difference'

const language = new Compartment()

export function Assembly() {
  const { asm, asmTarget, stale } = useSession()
  const host = useRef<HTMLDivElement>(null)
  const view = useRef<EditorView>(null)

  useEffect(() => {
    const v = new EditorView({
      parent: host.current!,
      extensions: [
        lineNumbers(),
        drawSelection(),
        highlightSelectionMatches(),
        keymap.of([...defaultKeymap, ...searchKeymap]),
        EditorState.readOnly.of(true),
        EditorView.contentAttributes.of({ 'aria-label': 'Assembly', tabindex: '0' }),
        language.of([]),
        codeTheme,
      ],
    })
    view.current = v
    return () => v.destroy()
  }, [])

  useEffect(() => {
    view.current!.dispatch({ effects: language.reconfigure(asmLanguage(asmTarget)) })
  }, [asmTarget])

  useEffect(() => {
    const v = view.current!
    const old = v.state.doc.toString()
    if (old !== asm) v.dispatch({ changes: difference(old, asm) })
  }, [asm])

  return (
    <div className="flex h-full min-h-0 flex-col">
      {stale && asm && (
        <p className="border-b bg-destructive/10 px-3 py-1.5 text-destructive">
          Out of date: the program does not compile. This is the last assembly that did.
        </p>
      )}
      <div ref={host} className="min-h-0 flex-1" />
    </div>
  )
}
