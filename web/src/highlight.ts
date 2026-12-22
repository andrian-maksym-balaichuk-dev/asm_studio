// Just enough highlighting for assembly, IR and the listings on this page.
const token =
  /(;[^\n]*|\/\/[^\n]*)|\b(mov|add|sub|mul|div|cmp|jmp|je|jne|jl|jle|jg|jge|ret|call|push|pop|load|store|const|copy|brtrue|fn|asm|volatile)\b|\b([rv]\d+)\b|(-?\b\d+\b)|^([ \t]*\.?[A-Za-z_]\w*:)/gm
const program = /(\/\/[^\n]*)|\b(fn|let|if|else|while|return)\b|\b(mem)\b|(\b\d+\b)|(\b[A-Za-z_]\w*(?=\())/g
const classes = ['tk-com', 'tk-key', 'tk-reg', 'tk-num', 'tk-fn']

/** Matches lang::IsProgram: the first line of code starts with "fn ". */
export const isProgram = (source: string) => /^(\s|\/\/[^\n]*\n)*fn /.test(source)

/** Replaces the content of target with the highlighted text. Text nodes only, so input is never parsed as HTML. */
export function highlight(target: Element, text: string, cLike = false) {
  const out: (string | Node)[] = []
  let last = 0
  for (const match of text.matchAll(cLike ? program : token)) {
    const span = document.createElement('span')
    span.className = classes[match.slice(1).findIndex((group) => group !== undefined)]
    span.textContent = match[0]
    out.push(text.slice(last, match.index), span)
    last = match.index + match[0].length
  }
  out.push(text.slice(last))
  target.replaceChildren(...out)
}
