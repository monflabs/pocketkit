// The assembly that pkforth made, read-only. Only what changed is replaced, so that the view
// stays where it was scrolled. When the program does not compile, its errors are shown instead.
import { defaultKeymap } from '@codemirror/commands'
import { highlightSelectionMatches, searchKeymap } from '@codemirror/search'
import { Compartment, EditorState } from '@codemirror/state'
import { drawSelection, EditorView, keymap, lineNumbers } from '@codemirror/view'
import { useEffect, useRef } from 'react'
import { useSession } from '../app/session'
import { asm as asmLanguage } from '../lang/asm'
import { codeTheme } from '../lang/theme'
import { cn } from '@/lib/utils'
import { difference } from './difference'
import { Message } from './Message'

const language = new Compartment()

export function Assembly() {
  const { asm, asmTarget, errors } = useSession()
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

  // The view is hidden, not removed: once the program compiles again, it is where it was.
  return (
    <div className="relative h-full min-h-0">
      {errors && (
        <section aria-label="Errors" className="absolute inset-0 overflow-auto p-3 font-mono text-[13px] leading-normal break-words whitespace-pre-wrap">
          <p className="mb-2 font-sans text-sm">The program does not compile.</p>
          {errors.map((e, i) => (
            <div key={i}>
              <Message text={e} error />
            </div>
          ))}
        </section>
      )}
      <div ref={host} className={cn('h-full', errors && 'invisible')} />
    </div>
  )
}
