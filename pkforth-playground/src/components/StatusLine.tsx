// The state of the program: what it does or how it ended, its cycles, its size and its time.
import { useSession, type Activity } from '../app/session'
import { TARGET_NAMES } from '../engine/messages'
import { cn } from '@/lib/utils'

const TEXT: Record<Activity, string> = {
  idle: 'Ready',
  compiling: 'Compiling',
  running: 'Running',
  waiting: 'Waiting for a key',
  returned: 'Returned',
  stopped: 'Stopped',
  error: 'Error',
  failed: 'Does not compile',
  'stopped compiling': 'Stopped while compiling',
}

export function StatusLine() {
  const { activity, cycles, bytes, ms, stale, target } = useSession()
  const bad = activity === 'error' || activity === 'failed'
  const live = activity === 'running' || activity === 'waiting'
  return (
    <footer className="flex flex-wrap items-center gap-x-4 border-t px-3 py-1.5 text-xs text-muted-foreground tabular-nums">
      <span role="status" className={cn('font-medium', bad ? 'text-destructive' : live ? 'text-primary' : 'text-foreground')}>
        {TEXT[activity]}
      </span>
      {cycles > 0 && <span>{cycles.toLocaleString('en')} cycles</span>}
      {bytes > 0 && !stale && <span>{bytes.toLocaleString('en')} bytes</span>}
      {ms > 0 && <span>{ms < 1000 ? `${Math.max(1, Math.round(ms))} ms` : `${(ms / 1000).toFixed(1)} s`}</span>}
      <span className="ml-auto">{TARGET_NAMES[target]}</span>
    </footer>
  )
}
