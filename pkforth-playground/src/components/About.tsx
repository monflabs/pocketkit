import { Dialog, DialogContent, DialogDescription, DialogHeader, DialogTitle } from './ui/dialog'

const REPOSITORY = 'https://github.com/monflabs/pocketkit'
const PARTS: [name: string, address: string, what: string, licence: string][] = [
  ['pkforth', `${REPOSITORY}/tree/main/pkforth`, 'the compiler and the simulators', 'MIT, with parts of Forth850, BSD-3-Clause'],
  ['Musashi', 'https://github.com/kstenerud/Musashi', 'the 68000, by Karl Stenerud', 'MIT'],
  ['MAME', 'https://github.com/mamedev/mame', 'the LH5801 core, by Peter Trauner', 'BSD-3-Clause'],
]
const Link = ({ to, children }: { to: string; children: string }) => (
  <a href={to} target="_blank" rel="noreferrer" className="text-primary underline underline-offset-2">{children}</a>
)
const Key = ({ children }: { children: string }) => <kbd className="rounded-sm border bg-muted px-1.5 font-mono text-xs">{children}</kbd>

export function About({ open, onOpenChange, onClosed, mac }: { open: boolean; onOpenChange: (open: boolean) => void; onClosed: () => void; mac: boolean }) {
  const command = mac ? '⌘' : 'Ctrl'
  return (
    <Dialog open={open} onOpenChange={onOpenChange}>
      <DialogContent
        className="max-h-[90dvh] overflow-y-auto"
        onCloseAutoFocus={(e) => {
          e.preventDefault()
          onClosed()
        }}
      >
        <DialogHeader>
          <DialogTitle>pkforth playground</DialogTitle>
          <DialogDescription>
            pkforth {__PKFORTH_VERSION__} compiles Forth to assembly for eight processors, and a simulator runs the program. All of it
            runs in this browser: nothing you type is sent anywhere.
          </DialogDescription>
        </DialogHeader>
        <h3 className="font-semibold">Keyboard</h3>
        <dl className="grid grid-cols-[auto_1fr] items-baseline gap-x-4 gap-y-1.5">
          <dt><Key>{command}</Key> <Key>Enter</Key></dt><dd>Execute</dd>
          <dt><Key>{command}</Key> <Key>.</Key></dt><dd>Stop</dd>
          <dt><Key>Esc</Key> <Key>Tab</Key></dt><dd>Leave the editor, where Tab alone indents</dd>
          <dt><Key>← ↑ → ↓</Key></dt><dd>Move in the snippets, or move a divider</dd>
        </dl>
        <h3 className="font-semibold">Made of</h3>
        <ul className="space-y-1">
          {PARTS.map(([name, address, what, licence]) => (
            <li key={name}><Link to={address}>{name}</Link>: {what} <span className="text-muted-foreground">({licence})</span></li>
          ))}
        </ul>
        <p>
          The full licences: <Link to={`${import.meta.env.BASE_URL}licenses/programs.txt`}>the programs and the style</Link>,{' '}
          <Link to={`${import.meta.env.BASE_URL}licenses/packages.txt`}>the JavaScript packages</Link>.
        </p>
      </DialogContent>
    </Dialog>
  )
}
