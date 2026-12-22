// The program survives a reload, and a link carries it to someone else.
const key = 'asmstudio.source'
const prefix = '#code='

const encode = (text: string) =>
  btoa(String.fromCharCode(...new TextEncoder().encode(text))).replaceAll('+', '-').replaceAll('/', '_')

const decode = (data: string) => {
  const bytes = atob(data.replaceAll('-', '+').replaceAll('_', '/'))
  return new TextDecoder().decode(Uint8Array.from(bytes, (byte) => byte.charCodeAt(0)))
}

/** The program to open with: from the link, else the last one typed. */
export function restore(): string | undefined {
  if (location.hash.startsWith(prefix)) {
    try {
      return decode(location.hash.slice(prefix.length))
    } catch {
      // A damaged link falls back to the saved program.
    }
  }
  try {
    return localStorage.getItem(key) ?? undefined
  } catch {
    return undefined // storage can be blocked
  }
}

export function save(source: string) {
  // The link names the old program; left in place it would win over this one on reload.
  if (location.hash.startsWith(prefix)) history.replaceState(null, '', location.pathname + location.search)
  try {
    localStorage.setItem(key, source)
  } catch {
    // Without storage there is nothing to keep it in.
  }
}

/** Puts the program in the address bar and on the clipboard. */
export async function share(source: string): Promise<string> {
  history.replaceState(null, '', prefix + encode(source))
  try {
    await navigator.clipboard.writeText(location.href)
    return 'link copied'
  } catch {
    return 'the link is in the address bar'
  }
}
