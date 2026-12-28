// What the page keeps in the browser: the settings and the scratchpad. A browser can refuse
// (private windows, a full disk): the page then works without keeping anything.
const PREFIX = 'pkforth-playground:'

export function load<T>(key: string, fallback: T): T {
  try {
    const text = localStorage.getItem(PREFIX + key)
    return text === null ? fallback : (JSON.parse(text) as T)
  } catch {
    return fallback
  }
}

export function save(key: string, value: unknown): boolean {
  try {
    localStorage.setItem(PREFIX + key, JSON.stringify(value))
    return true
  } catch {
    return false
  }
}
