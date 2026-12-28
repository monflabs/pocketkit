// The page: a toolbar; the snippets, the code over its README, the results. On a narrow screen,
// one of these three at a time.
import { X } from 'lucide-react'
import { useEffect, useLayoutEffect, useState, useSyncExternalStore, type ReactNode } from 'react'
import { flushSync } from 'react-dom'
import { Group, Panel, Separator, useDefaultLayout } from 'react-resizable-panels'
import { Assembly } from '../components/Assembly'
import { Console } from '../components/Console'
import { Editor } from '../components/Editor'
import { Readme } from '../components/Readme'
import { SnippetTree } from '../components/SnippetTree'
import { StatusLine } from '../components/StatusLine'
import { Toolbar } from '../components/Toolbar'
import {
  AlertDialog, AlertDialogAction, AlertDialogCancel, AlertDialogContent, AlertDialogDescription, AlertDialogFooter, AlertDialogHeader, AlertDialogTitle,
} from '../components/ui/alert-dialog'
import { Tabs, TabsContent, TabsList, TabsTrigger } from '../components/ui/tabs'
import { TooltipProvider } from '../components/ui/tooltip'
import { session, useSession, type State } from './session'
import type { SnippetNode } from './snippets'
import { load, save } from './storage'

const storage = {
  getItem: (key: string) => load<string | null>(key, null),
  setItem: (key: string, value: string) => void save(key, value),
}

function useMedia(query: string) {
  return useSyncExternalStore(
    (f) => {
      const m = matchMedia(query)
      m.addEventListener('change', f)
      return () => m.removeEventListener('change', f)
    },
    () => matchMedia(query).matches,
  )
}

/** panels side by side, or one over the other, that keep the sizes given to them */
function Panels({ id, orientation, panels }: { id: string; orientation: 'horizontal' | 'vertical'; panels: [name: string, size: string, content: ReactNode][] }) {
  const layout = useDefaultLayout({ id, storage })
  const bar = orientation === 'horizontal' ? 'w-1' : 'h-1'
  return (
    <Group id={id} orientation={orientation} defaultLayout={layout.defaultLayout} onLayoutChanged={layout.onLayoutChanged}>
      {panels.flatMap(([name, size, content], i) => [
        i > 0 && <Separator key={`${name}-bar`} className={`${bar} bg-border outline-none hover:bg-ring focus-visible:bg-ring`} />,
        <Panel key={name} id={name} defaultSize={size} minSize="10%">{content}</Panel>,
      ])}
    </Group>
  )
}

function Code() {
  const { readme } = useSession()
  if (!readme) return <Editor />
  return <Panels id="code" orientation="vertical" panels={[['editor', '65%', <Editor />], ['readme', '35%', <Readme text={readme} />]]} />
}

function Results() {
  const { tab } = useSession()
  return (
    <div className="flex h-full min-h-0 flex-col">
      <Tabs value={tab} onValueChange={(t) => session.show({ tab: t as State['tab'] })} className="min-h-0 flex-1 gap-0">
        <TabsList variant="line" className="h-9 px-2">
          <TabsTrigger value="console">Console</TabsTrigger>
          <TabsTrigger value="assembly">Assembly</TabsTrigger>
        </TabsList>
        {/* both stay: the console keeps the keys, the assembly keeps its place */}
        <TabsContent forceMount value="console" className="min-h-0 border-t data-[state=inactive]:hidden"><Console /></TabsContent>
        <TabsContent forceMount value="assembly" className="min-h-0 border-t data-[state=inactive]:hidden"><Assembly /></TabsContent>
      </Tabs>
      <StatusLine />
    </div>
  )
}

export function App() {
  const { node, readme, dirty, notice, settings, pane } = useSession()
  const [leavingFor, setLeavingFor] = useState<SnippetNode | null>(null)
  const narrow = useMedia('(max-width: 767px)')
  const systemDark = useMedia('(prefers-color-scheme: dark)')
  const dark = settings.theme === 'system' ? systemDark : settings.theme === 'dark'

  // before the first paint: no flash of the other theme
  useLayoutEffect(() => void document.documentElement.classList.toggle('dark', dark), [dark])

  const execute = () => {
    flushSync(() => session.show({ pane: 'results', tab: 'console' })) // the console must be there to take the keyboard
    session.execute()
  }

  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (!(e.metaKey || e.ctrlKey) || e.altKey || e.shiftKey) return
      if (e.key === 'Enter') execute()
      else if (e.key === '.') session.stop()
      else return
      e.preventDefault()
      e.stopPropagation()
    }
    addEventListener('keydown', onKey, true) // before the editor
    return () => removeEventListener('keydown', onKey, true)
  }, [])

  const show = (wanted: SnippetNode) => {
    session.show({ pane: 'code' })
    void session.open(wanted)
  }
  const open = (wanted: SnippetNode) => {
    if (wanted.url === node?.url) session.show({ pane: 'code' })
    else if (dirty) setLeavingFor(wanted)
    else show(wanted)
  }

  const tree = <SnippetTree onOpen={open} />
  const program = !node || !!node.files
  const code = !node ? null : program ? <Code /> : <Readme text={readme} />
  return (
    <TooltipProvider>
      <div className="flex h-dvh flex-col">
        <Toolbar dark={dark} onExecute={execute} />
        {notice && (
          <div role="alert" className="flex items-center gap-2 border-b bg-accent px-3 py-1.5 text-accent-foreground">
            <span className="flex-1">{notice}</span>
            <button type="button" aria-label="Close" onClick={() => session.dismissNotice()}><X className="size-4" /></button>
          </div>
        )}
        <main className="min-h-0 flex-1">
          {narrow ? (
            <Tabs value={program || pane === 'snippets' ? pane : 'code'} onValueChange={(p) => session.show({ pane: p as State['pane'] })} className="h-full gap-0">
              <TabsList className="w-full rounded-none">
                <TabsTrigger value="snippets">Snippets</TabsTrigger>
                <TabsTrigger value="code">{program ? 'Code' : 'README'}</TabsTrigger>
                {program && <TabsTrigger value="results">Results</TabsTrigger>}
              </TabsList>
              <TabsContent value="snippets" className="min-h-0">{tree}</TabsContent>
              <TabsContent forceMount value="code" className="min-h-0 data-[state=inactive]:hidden">{code}</TabsContent>
              {program && (
                <TabsContent forceMount value="results" className="min-h-0 data-[state=inactive]:hidden"><Results /></TabsContent>
              )}
            </Tabs>
          ) : program ? (
            <Panels key="program" id="page" orientation="horizontal" panels={[['snippets', '18%', tree], ['code', '44%', code], ['results', '38%', <Results />]]} />
          ) : (
            <Panels key="readme" id="page-readme" orientation="horizontal" panels={[['snippets', '18%', tree], ['readme', '82%', code]]} />
          )}
        </main>
      </div>
      <AlertDialog open={!!leavingFor} onOpenChange={(o) => !o && setLeavingFor(null)}>
        <AlertDialogContent>
          <AlertDialogHeader>
            <AlertDialogTitle>Discard your changes?</AlertDialogTitle>
            <AlertDialogDescription>
              You have edited {node?.name}. Only the scratchpad is kept: opening another snippet loses your changes.
            </AlertDialogDescription>
          </AlertDialogHeader>
          <AlertDialogFooter>
            <AlertDialogCancel>Keep editing</AlertDialogCancel>
            <AlertDialogAction onClick={() => leavingFor && show(leavingFor)}>Discard changes</AlertDialogAction>
          </AlertDialogFooter>
        </AlertDialogContent>
      </AlertDialog>
    </TooltipProvider>
  )
}
