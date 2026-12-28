import { BookOpen, Eraser, Info, Moon, Play, SlidersHorizontal, Square, Sun } from 'lucide-react'
import { useRef, useState, type ReactNode } from 'react'
import { session, useSession, type Settings } from '../app/session'
import { supports } from '../app/snippets'
import { TARGET_NAMES, TARGETS, type Target } from '../engine/messages'
import { About } from './About'
import { Button } from './ui/button'
import {
  DropdownMenu, DropdownMenuCheckboxItem, DropdownMenuContent, DropdownMenuItem, DropdownMenuLabel, DropdownMenuRadioGroup, DropdownMenuRadioItem, DropdownMenuSeparator, DropdownMenuTrigger,
} from './ui/dropdown-menu'
import { Tooltip, TooltipContent, TooltipTrigger } from './ui/tooltip'

const DOCUMENTATION = 'https://monflabs.github.io/pocketkit/#/pkforth/00-introduction'
const MAC = /Mac|iPhone|iPad/.test(navigator.platform)
const shortcut = (key: string) => (MAC ? `⌘${key}` : `Ctrl+${key}`)

function Tip({ text, children }: { text: string; children: ReactNode }) {
  return (
    <Tooltip>
      <TooltipTrigger asChild>{children}</TooltipTrigger>
      <TooltipContent>{text}</TooltipContent>
    </Tooltip>
  )
}

function Check({ name, label }: { name: 'auto' | 'wrap' | 'preserve'; label: string }) {
  const { settings } = useSession()
  return (
    <label className="flex items-center gap-1.5 whitespace-nowrap">
      <input type="checkbox" className="size-4 accent-primary" checked={settings[name]} onChange={(e) => session.setSettings({ [name]: e.target.checked })} />
      {label}
    </label>
  )
}

function Choice<K extends 'optimize' | 'comments' | 'float'>({ name, label, values }: { name: K; label: string; values: [Settings[K], string][] }) {
  const { settings } = useSession()
  return (
    <>
      <DropdownMenuLabel>{label}</DropdownMenuLabel>
      <DropdownMenuRadioGroup value={settings[name]} onValueChange={(v) => session.setSettings({ [name]: v })}>
        {values.map(([value, text]) => (
          <DropdownMenuRadioItem key={value} value={value}>{text}</DropdownMenuRadioItem>
        ))}
      </DropdownMenuRadioGroup>
    </>
  )
}

export function Toolbar({ dark, onExecute }: { dark: boolean; onExecute: () => void }) {
  const { node, target, activity, settings } = useSession()
  const [about, setAbout] = useState(false)
  const aboutButton = useRef<HTMLButtonElement>(null)
  const optionsButton = useRef<HTMLButtonElement>(null)
  const program = !!node?.files
  const busy = activity === 'running' || activity === 'waiting' || activity === 'compiling'
  return (
    <header className="flex flex-wrap items-center gap-x-3 gap-y-2 border-b px-3 py-2">
      <h1 className="mr-1 font-mono font-semibold text-primary max-sm:sr-only">pkforth</h1>
      <Tip text={`Compile and run the program (${shortcut('↵')})`}>
        <Button size="sm" onClick={onExecute} disabled={!program}><Play /> Execute</Button>
      </Tip>
      <Tip text={`Stop the program (${shortcut('.')})`}>
        <Button size="sm" variant="secondary" onClick={() => session.stop()} disabled={!busy}><Square /> Stop</Button>
      </Tip>
      <Check name="auto" label="Auto Execute" />
      <label className="flex items-center gap-1.5">
        Target
        <select
          className="h-8 w-28 rounded-md border border-input bg-background px-2 outline-none focus-visible:ring-2 focus-visible:ring-ring"
          value={target}
          onChange={(e) => session.setSettings({ target: e.target.value as Target })}
        >
          {TARGETS.map((t) => (
            <option key={t} value={t} disabled={node ? !supports(node, t) : false}>
              {TARGET_NAMES[t]}{node && !supports(node, t) ? ' (not for this snippet)' : ''}
            </option>
          ))}
        </select>
      </label>
      <DropdownMenu modal={false}>
        <DropdownMenuTrigger asChild>
          <Button ref={optionsButton} size="sm" variant="outline"><SlidersHorizontal /> Options</Button>
        </DropdownMenuTrigger>
        <DropdownMenuContent align="start">
          <Choice name="optimize" label="Optimise" values={[['speed', 'For speed'], ['size', 'For size'], ['none', 'Not at all']]} />
          <DropdownMenuSeparator />
          <Choice name="comments" label="Forth source in the assembly" values={[['none', 'None'], ['lines', 'Each line'], ['code', 'Each word']]} />
          <DropdownMenuSeparator />
          <Choice name="float" label="Floats" values={[['f32', '32 bits'], ['f32-stack', '32 bits, own stack'], ['f64', '64 bits'], ['f64-stack', '64 bits, own stack']]} />
          {/* on a narrow screen, what the right of the toolbar has on a wide one */}
          <div className="md:hidden">
            <DropdownMenuSeparator />
            <DropdownMenuCheckboxItem checked={settings.wrap} onCheckedChange={(wrap) => session.setSettings({ wrap })}>Word Wrap</DropdownMenuCheckboxItem>
            <DropdownMenuCheckboxItem checked={settings.preserve} onCheckedChange={(preserve) => session.setSettings({ preserve })}>Preserve Console</DropdownMenuCheckboxItem>
            <DropdownMenuCheckboxItem checked={dark} onCheckedChange={(d) => session.setSettings({ theme: d ? 'dark' : 'light' })}>Dark theme</DropdownMenuCheckboxItem>
            <DropdownMenuItem inset onSelect={() => session.clearConsole()}>Clear the console</DropdownMenuItem>
            <DropdownMenuItem inset asChild><a href={DOCUMENTATION} target="_blank" rel="noreferrer">Documentation</a></DropdownMenuItem>
            <DropdownMenuItem inset onSelect={() => setAbout(true)}>About</DropdownMenuItem>
          </div>
        </DropdownMenuContent>
      </DropdownMenu>
      <div className="ml-auto flex flex-wrap items-center gap-x-3 gap-y-2 max-md:hidden">
        <Tip text="Clear the console">
          <Button size="sm" variant="ghost" onClick={() => session.clearConsole()}><Eraser /> Clear</Button>
        </Tip>
        <Check name="wrap" label="Word Wrap" />
        <Check name="preserve" label="Preserve Console" />
        <Button size="sm" variant="ghost" asChild>
          <a href={DOCUMENTATION} target="_blank" rel="noreferrer"><BookOpen /> Documentation</a>
        </Button>
        <Tip text={dark ? 'Light theme' : 'Dark theme'}>
          <Button size="icon-sm" variant="ghost" aria-label={dark ? 'Light theme' : 'Dark theme'} onClick={() => session.setSettings({ theme: dark ? 'light' : 'dark' })}>
            {dark ? <Sun /> : <Moon />}
          </Button>
        </Tip>
        <Tip text="About this page, its keys and its licences">
          <Button ref={aboutButton} size="icon-sm" variant="ghost" aria-label="About" onClick={() => setAbout(true)}><Info /></Button>
        </Tip>
      </div>
      <About
        open={about}
        onOpenChange={setAbout}
        onClosed={() => (aboutButton.current?.offsetParent ? aboutButton : optionsButton).current?.focus()}
        mac={MAC}
      />
    </header>
  )
}
