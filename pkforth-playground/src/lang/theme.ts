// How the editor and the assembly look; the colours are the variables of index.css.
import { HighlightStyle, syntaxHighlighting } from '@codemirror/language'
import { search } from '@codemirror/search'
import { EditorView, ViewPlugin } from '@codemirror/view'
import { tags as t } from '@lezer/highlight'

const colours = HighlightStyle.define([
  { tag: t.comment, color: 'var(--hl-comment)', fontStyle: 'italic' },
  { tag: [t.keyword, t.controlKeyword], color: 'var(--hl-keyword)' },
  { tag: [t.definition(t.variableName), t.labelName], color: 'var(--hl-name)', fontWeight: '600' },
  { tag: t.string, color: 'var(--hl-string)' },
  { tag: t.number, color: 'var(--hl-number)' },
  { tag: t.special(t.variableName), color: 'var(--hl-register)' },
  { tag: t.meta, color: 'var(--hl-meta)' },
])

// The search panel (Ctrl-F or Cmd-F), above the text. CodeMirror's own colours are for its light and
// dark themes; the page's are these variables, the same in both.
const searchPanel = [
  search({ top: true }),
  // A click on Next leaves the keyboard in the field, for Enter and Escape. (Safari takes it away
  // from the panel: it gives no focus to a button that is clicked.)
  ViewPlugin.define(({ dom }) => {
    const keep = (e: MouseEvent) => {
      if ((e.target as Element).closest('.cm-search button')) e.preventDefault()
    }
    dom.addEventListener('mousedown', keep)
    return { destroy: () => dom.removeEventListener('mousedown', keep) }
  }),
  EditorView.theme({
    '.cm-panels.cm-panels-top': { borderBottom: '1px solid var(--border)' },
    '.cm-panel.cm-search': {
      display: 'flex',
      flexWrap: 'wrap',
      alignItems: 'center',
      gap: '6px',
      padding: '6px 36px 6px 8px', // the close button is on the right
      fontFamily: 'var(--font-sans)',
      '& br': { display: 'none' },
      '& [name^=replace]': { order: '2' },
      '& input, & button, & label': { margin: '0' },
      '& label': { display: 'inline-flex', alignItems: 'center', gap: '4px', padding: '0 4px', fontSize: '12px', cursor: 'pointer' },
      '& input[type=checkbox]': { margin: '0', width: '14px', height: '14px', accentColor: 'var(--primary)' },
      '& [name=close]': {
        top: '6px',
        right: '8px',
        width: '26px',
        height: '26px',
        borderRadius: 'var(--radius-sm)',
        fontSize: '18px',
        lineHeight: '1',
        cursor: 'pointer',
      },
      '& [name=close]:hover': { backgroundColor: 'var(--accent)' },
    },
    // Replace on a line of its own
    '.cm-panel.cm-search:has([name=replace])::after': { content: '""', order: '1', flexBasis: '100%', height: '0', marginTop: '-6px' },
    '.cm-textfield': {
      height: '26px',
      minWidth: '0',
      width: '200px',
      padding: '0 8px',
      border: '1px solid var(--input)',
      borderRadius: 'var(--radius-sm)',
      backgroundColor: 'var(--background)',
      color: 'var(--foreground)',
      fontFamily: 'var(--font-mono)',
      fontSize: 'var(--code-size)',
    },
    '.cm-textfield::placeholder': { color: 'var(--muted-foreground)', opacity: '1' },
    '.cm-button, .cm-button:active': {
      height: '26px',
      padding: '0 10px',
      border: '1px solid var(--input)',
      borderRadius: 'var(--radius-sm)',
      backgroundImage: 'none',
      backgroundColor: 'var(--secondary)',
      color: 'var(--secondary-foreground)',
      fontSize: '12px',
      textTransform: 'capitalize',
      cursor: 'pointer',
    },
    '.cm-button:hover': { backgroundColor: 'var(--accent)' },
    '.cm-textfield:focus-visible, .cm-button:focus-visible, .cm-panel.cm-search input:focus-visible, .cm-panel.cm-search [name=close]:focus-visible': {
      outline: '2px solid var(--ring)',
      outlineOffset: '1px',
    },
    // the other places of the word selected in the text
    '.cm-selectionMatch': { backgroundColor: 'var(--match)' },
    // every match, then the one that Next and Previous stop at
    '.cm-searchMatch': { backgroundColor: 'var(--match)', borderRadius: '2px' },
    '.cm-searchMatch-selected': { backgroundColor: 'var(--match-current)', outline: '1px solid var(--foreground)' },
  }),
]

export const codeTheme = [
  searchPanel,
  syntaxHighlighting(colours),
  EditorView.theme({
    '&': { height: '100%', fontSize: 'var(--code-size)', backgroundColor: 'transparent' },
    '&.cm-focused': { outline: 'none' },
    '.cm-scroller': { fontFamily: 'var(--font-mono)', lineHeight: '1.5' },
    '.cm-gutters': { backgroundColor: 'transparent', color: 'var(--muted-foreground)', border: 'none' },
    '.cm-activeLine, .cm-activeLineGutter': { backgroundColor: 'color-mix(in oklab, var(--accent) 45%, transparent)' },
    '.cm-cursor': { borderLeftColor: 'var(--foreground)' },
    '&.cm-focused > .cm-scroller > .cm-selectionLayer .cm-selectionBackground, .cm-selectionBackground': {
      backgroundColor: 'color-mix(in oklab, var(--ring) 35%, transparent)',
    },
    '.cm-panels, .cm-tooltip': { backgroundColor: 'var(--popover)', color: 'var(--popover-foreground)', borderColor: 'var(--border)' },
  }),
]
