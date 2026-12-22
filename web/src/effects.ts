// Page behaviour shared with the portfolio: scroll bar, spotlight, reveals, navigation and the Easter egg.
const reducedMotion = () => window.matchMedia('(prefers-reduced-motion: reduce)').matches

function scrollBar() {
  const bar = document.getElementById('scrollBar')!
  const update = () => {
    const page = document.documentElement
    const max = page.scrollHeight - page.clientHeight
    bar.style.width = `${max > 0 ? (page.scrollTop / max) * 100 : 0}%`
  }
  window.addEventListener('scroll', () => requestAnimationFrame(update), { passive: true })
}

// A light that follows the mouse across cards.
function spotlight() {
  document.addEventListener('pointermove', (event) => {
    const card = (event.target as Element).closest?.<HTMLElement>('.card')
    if (!card) return
    const box = card.getBoundingClientRect()
    card.style.setProperty('--mx', `${event.clientX - box.left}px`)
    card.style.setProperty('--my', `${event.clientY - box.top}px`)
  }, { passive: true })
}

function reveal() {
  const observer = new IntersectionObserver((entries) => {
    for (const entry of entries) {
      if (!entry.isIntersecting) continue
      entry.target.classList.add('in')
      observer.unobserve(entry.target)
    }
  })
  document.querySelectorAll('.reveal').forEach((element) => observer.observe(element))
}

function navigation() {
  const links = [...document.querySelectorAll<HTMLAnchorElement>('#links a[href^="#"]')]
  const marker = document.getElementById('marker')!
  const name = document.getElementById('section')!
  let current = ''

  const show = () => {
    const link = links.find((candidate) => candidate.hash === `#${current}`)
    for (const other of links) other.removeAttribute('aria-current')
    link?.setAttribute('aria-current', 'true')
    marker.hidden = !link
    if (link) {
      marker.style.transform = `translateX(${link.offsetLeft}px)`
      marker.style.width = `${link.offsetWidth}px`
    }
    name.textContent = link ? `::${current}` : ''
  }

  // A section is current while it crosses a thin band 40% down the screen.
  const observer = new IntersectionObserver((entries) => {
    for (const entry of entries) {
      if (entry.isIntersecting) current = entry.target.id
    }
    show()
  }, { rootMargin: '-40% 0px -59% 0px' })
  document.querySelectorAll('main > section').forEach((section) => observer.observe(section))
  window.addEventListener('resize', show)

  const menu = document.getElementById('menu') as HTMLDialogElement
  document.getElementById('menuButton')!.addEventListener('click', () => menu.showModal())
  menu.addEventListener('click', (event) => {
    // The dialog element itself is only hit outside the card.
    if (event.target === menu || (event.target as Element).closest('a')) menu.close()
  })
}

// Hidden: click empty background for C++ sparks; five quick clicks "crash" the page.
const sparks = ['::', '->', '<T>', '&&', '{ }', 'auto', '<=>', '++', 'move', '[[]]']

function burst(x: number, y: number) {
  if (reducedMotion()) return
  for (let i = 0; i < 12; i++) {
    const spark = document.createElement('span')
    spark.className = 'spark'
    spark.textContent = sparks[Math.floor(Math.random() * sparks.length)]
    spark.style.left = `${x}px`
    spark.style.top = `${y}px`
    spark.setAttribute('aria-hidden', 'true')
    document.body.append(spark)
    const angle = (i / 12) * Math.PI * 2
    const far = 60 + Math.random() * 90
    spark.animate(
      [
        { transform: 'translate(-50%, -50%) scale(0.6)', opacity: 1 },
        { transform: `translate(${Math.cos(angle) * far}px, ${Math.sin(angle) * far}px)`, opacity: 0 },
      ],
      { duration: 900, easing: 'cubic-bezier(.2,.8,.2,1)' },
    ).onfinish = () => spark.remove()
  }
}

export function crash() {
  const dialog = document.createElement('dialog')
  dialog.className = 'crash'
  dialog.setAttribute('aria-labelledby', 'crash-title')
  dialog.innerHTML = `
    <h2 id="crash-title">Segmentation fault (core dumped)</h2>
    <pre>#0  curiosity ()      at effects.cpp:5
#1  visitor::click () at playground.cpp:42
#2  main ()           at you.cpp:1</pre>
    <p>Just kidding. You found the Easter egg, and no memory was harmed.</p>
    <form method="dialog"><button class="btn btn-primary">return 0;</button></form>`
  dialog.addEventListener('close', () => dialog.remove())
  document.body.append(dialog)
  dialog.showModal()
}

function easterEgg() {
  let clicks: number[] = []
  document.addEventListener('click', (event) => {
    if (!(event.target as Element).matches?.('html, body, main, section, footer, .container')) return
    burst(event.clientX, event.clientY)
    const now = Date.now()
    clicks = [...clicks.filter((time) => now - time < 2000), now]
    if (clicks.length >= 5) {
      clicks = []
      crash()
    }
  })
}

export function startEffects() {
  scrollBar()
  spotlight()
  reveal()
  navigation()
  easterEgg()
  document.getElementById('year')!.textContent = String(new Date().getFullYear())
}
