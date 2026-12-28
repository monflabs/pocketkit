// A snippet's README. react-markdown shows raw HTML as text, and drops the addresses that are
// not links of the web.
import Markdown from 'react-markdown'
import remarkGfm from 'remark-gfm'

export function Readme({ text }: { text: string }) {
  return (
    <article className="readme h-full overflow-auto" aria-label="README">
      <Markdown
        remarkPlugins={[remarkGfm]}
        components={{ a: ({ href, children }) => <a href={href} target="_blank" rel="noreferrer">{children}</a> }}
      >
        {text}
      </Markdown>
    </article>
  )
}
