// What the program prints, and the keys typed for it. An invisible text field takes the keys:
// it also brings up the keyboard of a phone.
import { useEffect, useLayoutEffect, useRef, useState } from 'react'
import { session, useConsole, useSession } from '../app/session'
import { parseDiagnostic } from '../engine/diagnostics'
import type { Block } from '../engine/console'
import { cn } from '@/lib/utils'

/** the bytes of a text typed or pasted; Return is 13 */
const bytes = (text: string) =>
  [...text.replace(/\r\n|\n/g, '\r')].map((c) => c.codePointAt(0)!).filter((c) => c < 256)

function Message({ block }: { block: Block }) {
  const place = block.kind === 'error' ? parseDiagnostic(block.text.trimEnd()) : null
  const known = place && place.file in session.state.files
  const className = block.kind === 'error' ? 'text-destructive' : 'text-muted-foreground'
  if (!known) return <span className={className}>{block.text}</span>
  return (
    <button type="button" className={cn(className, 'block text-left underline-offset-2 hover:underline')} onClick={() => session.goTo(place)}>
      {block.text}
    </button>
  )
}

export function Console() {
  useConsole()
  const { settings, activity } = useSession()
  const [focused, setFocused] = useState(false)
  const box = useRef<HTMLDivElement>(null)
  const input = useRef<HTMLTextAreaElement>(null)
  const atEnd = useRef(true)
  const running = activity === 'running' || activity === 'waiting'

  useEffect(() => {
    session.focusConsole = () => input.current?.focus({ preventScroll: true })
    return () => void (session.focusConsole = () => {})
  }, [])

  // follow the output, unless the reader has scrolled up
  useLayoutEffect(() => {
    if (atEnd.current) box.current!.scrollTop = box.current!.scrollHeight
  })

  const { before, at, after } = session.console.current()
  return (
    <div className="relative h-full min-h-0 bg-lcd text-lcd-foreground">
      <div
        ref={box}
        role="log"
        aria-label="Console"
        aria-live="off"
        className={cn('h-full overflow-auto p-3 font-mono text-[13px] leading-normal', settings.wrap ? 'break-words whitespace-pre-wrap' : 'whitespace-pre')}
        onScroll={(e) => {
          const b = e.currentTarget
          atEnd.current = b.scrollHeight - b.scrollTop - b.clientHeight < 8
        }}
        onClick={() => {
          // a click gives the keyboard to the program; a selection is for copying
          if (getSelection()?.isCollapsed) session.focusConsole()
        }}
      >
        {session.console.blocks().map((b, i) => (b.kind === 'output' ? <span key={i}>{b.text}</span> : <Message key={i} block={b} />))}
        {before}
        {running ? (
          <span className={cn(focused ? 'cursor bg-lcd-foreground text-lcd' : 'outline outline-lcd-foreground/60', !at && 'inline-block w-[1ch]')} data-cursor>
            {at || '\u200b'}
          </span>
        ) : (
          at
        )}
        {after}
      </div>
      <textarea
        ref={input}
        aria-label="Keys for the program"
        className="pointer-events-none absolute bottom-0 left-0 h-6 w-px resize-none text-base opacity-0"
        autoCapitalize="off"
        autoComplete="off"
        autoCorrect="off"
        spellCheck={false}
        onFocus={() => setFocused(true)}
        onBlur={() => setFocused(false)}
        onKeyDown={(e) => {
          if (e.ctrlKey || e.metaKey || e.altKey) return
          const key = e.key === 'Enter' ? 13 : e.key === 'Backspace' ? 8 : e.key === 'Escape' ? 27 : 0
          if (!key) return // a character comes with onInput
          e.preventDefault()
          session.keys([key])
        }}
        onInput={(e) => {
          if ((e.nativeEvent as InputEvent).isComposing) return
          const field = e.currentTarget
          if (field.value) session.keys(bytes(field.value))
          field.value = ''
        }}
        onCompositionEnd={(e) => {
          const field = e.currentTarget
          if (field.value) session.keys(bytes(field.value))
          field.value = ''
        }}
      />
      {activity === 'waiting' && !focused && (
        <button
          type="button"
          className="absolute right-3 bottom-3 rounded-md bg-primary px-3 py-1.5 text-primary-foreground shadow-sm"
          onClick={() => session.focusConsole()}
        >
          The program waits for a key: click here, then type
        </button>
      )}
    </div>
  )
}
