/** the one change that makes b of a: what is before and after it is the same in both */
export function difference(a: string, b: string) {
  const max = Math.min(a.length, b.length)
  let from = 0
  while (from < max && a.charCodeAt(from) === b.charCodeAt(from)) from++
  let end = 0
  while (end < max - from && a.charCodeAt(a.length - 1 - end) === b.charCodeAt(b.length - 1 - end)) end++
  return { from, to: a.length - end, insert: b.slice(from, b.length - end) }
}
