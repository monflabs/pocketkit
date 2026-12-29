// One of pkforth's messages. When it names a place in the snippet, a click goes there.
import { session } from '../app/session'
import { parseDiagnostic } from '../engine/diagnostics'
import { cn } from '@/lib/utils'

export function Message({ text, error }: { text: string; error: boolean }) {
  const place = error ? parseDiagnostic(text.trimEnd()) : null
  const known = place && place.file in session.state.files
  const className = error ? 'text-destructive' : 'text-muted-foreground'
  if (!known) return <span className={className}>{text}</span>
  return (
    <button type="button" className={cn(className, 'block text-left underline-offset-2 hover:underline')} onClick={() => session.goTo(place)}>
      {text}
    </button>
  )
}
