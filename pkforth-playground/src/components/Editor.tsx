// The snippet's files, one tab for each. A file keeps its own undo history while the snippet is open.
import { defaultKeymap, history, historyKeymap, indentWithTab } from '@codemirror/commands'
import { indentUnit } from '@codemirror/language'
import { lintGutter, setDiagnostics } from '@codemirror/lint'
import { highlightSelectionMatches, searchKeymap } from '@codemirror/search'
import { Compartment, EditorState } from '@codemirror/state'
import { drawSelection, EditorView, highlightActiveLine, highlightActiveLineGutter, keymap, lineNumbers } from '@codemirror/view'
import { useLayoutEffect, useRef } from 'react'
import { session, useSession } from '../app/session'
import { Tabs, TabsContent, TabsList, TabsTrigger } from './ui/tabs'
import { forth } from '../lang/forth'
import { codeTheme } from '../lang/theme'
import type { Diagnostic } from '../engine/diagnostics'

const language = new Compartment()

const newState = (file: string, text: string) =>
  EditorState.create({
    doc: text,
    extensions: [
      lineNumbers(),
      highlightActiveLineGutter(),
      highlightActiveLine(),
      history(),
      drawSelection(),
      highlightSelectionMatches(),
      indentUnit.of('  '),
      lintGutter(),
      keymap.of([...defaultKeymap, ...historyKeymap, ...searchKeymap, indentWithTab]),
      language.of([]),
      codeTheme,
      EditorView.contentAttributes.of({ 'aria-label': 'Forth program', tabindex: '0', spellcheck: 'false' }),
      EditorView.updateListener.of((u) => {
        if (u.docChanged) session.edit(file, u.state.doc.toString())
      }),
    ],
  })

/** the place of a diagnostic: the word at its column, or the next one */
function place(state: EditorState, d: Diagnostic) {
  const line = state.doc.line(Math.min(Math.max(1, d.line), state.doc.lines))
  let from = Math.min(line.from + d.col - 1, line.to)
  from += /^\s*/.exec(state.sliceDoc(from, line.to))![0].length
  const word = /^\S+/.exec(state.sliceDoc(from, line.to))?.[0].length ?? 0
  return { from, to: from + word }
}

// Layout effects: the editor changes together with the session, so that no key typed meanwhile
// goes to the text of another snippet.
export function Editor() {
  const { files, file, opened, target, diagnostics } = useSession()
  const host = useRef<HTMLDivElement>(null)
  const view = useRef<EditorView>(null)
  const states = useRef({ opened: -1, file: '', saved: new Map<string, EditorState>() })

  useLayoutEffect(() => {
    const v = new EditorView({ parent: host.current! })
    view.current = v
    states.current = { opened: -1, file: '', saved: new Map() }
    return () => v.destroy()
  }, [])

  useLayoutEffect(() => {
    const v = view.current!
    const s = states.current
    if (s.opened !== opened) s.saved.clear()
    else if (s.file) s.saved.set(s.file, v.state)
    if (s.opened !== opened || s.file !== file) v.setState(s.saved.get(file) ?? newState(file, session.state.files[file] ?? ''))
    s.opened = opened
    s.file = file
  }, [opened, file])

  useLayoutEffect(() => {
    view.current!.dispatch({ effects: language.reconfigure(forth(target)) })
  }, [opened, file, target])

  useLayoutEffect(() => {
    const v = view.current!
    const mine = diagnostics.filter((d) => d.file === file)
    v.dispatch(setDiagnostics(v.state, mine.map((d) => ({ ...place(v.state, d), severity: d.severity, message: d.message }))))
  }, [opened, file, diagnostics])

  useLayoutEffect(() => {
    session.placeCursor = (d) => {
      const v = view.current!
      v.dispatch({ selection: { anchor: place(v.state, d).from }, scrollIntoView: true })
      v.focus()
    }
    return () => void (session.placeCursor = () => {})
  }, [])

  return (
    <Tabs value={file} onValueChange={(f) => session.showFile(f)} className="h-full min-h-0 gap-0">
        <TabsList variant="line" className="h-9 max-w-full justify-start overflow-x-auto px-2">
          {Object.keys(files).map((f) => (
            <TabsTrigger key={f} value={f} className="flex-none">
              {f}
              {diagnostics.some((d) => d.file === f && d.severity === 'error') && (
                <span className="size-2 rounded-full bg-destructive" role="img" aria-label="with errors" />
              )}
            </TabsTrigger>
          ))}
        </TabsList>
      {/* one editor for all the tabs */}
      <TabsContent forceMount value={file} ref={host} tabIndex={-1} className="min-h-0 border-t" />
    </Tabs>
  )
}
