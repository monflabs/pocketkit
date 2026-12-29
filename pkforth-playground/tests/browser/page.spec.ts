import AxeBuilder from '@axe-core/playwright'
import { devices, expect, test, type Page } from '@playwright/test'

const editor = (page: Page) => page.getByRole('textbox', { name: 'Forth program' })
const out = (page: Page) => page.getByRole('log', { name: 'Console' })
const status = (page: Page) => page.getByRole('status')
const execute = (page: Page) => page.getByRole('button', { name: 'Execute', exact: true }).click()
const stop = (page: Page) => page.getByRole('button', { name: 'Stop', exact: true }).click()
const snippet = (page: Page, name: string) => page.getByRole('treeitem', { name, exact: true })
const target = (page: Page) => page.getByLabel('Target')
const auto = (page: Page) => page.getByLabel('Auto Execute')
const assembly = async (page: Page) => {
  await page.getByRole('tab', { name: 'Assembly' }).click()
  return page.getByRole('textbox', { name: 'Assembly' })
}

/** a new text in the editor; it compiles by itself, and runs with Auto Execute */
async function write(page: Page, source: string) {
  await editor(page).press('ControlOrMeta+a') // fill's own selection may reach the editor too late in Firefox
  await editor(page).fill(source)
}

const errors: string[] = []
test.beforeEach(({ page }) => {
  errors.length = 0
  page.on('pageerror', (e) => errors.push(e.message))
  page.on('console', (m) => {
    // Firefox says this of Playwright's own script, when a test starts before the page is loaded
    if (m.text().includes('Layout was forced before the page was fully loaded')) return
    if (m.type() === 'error' || m.type() === 'warning') errors.push(m.text())
  })
})
test.afterEach(() => expect(errors).toEqual([]))

async function scratchpad(page: Page, query = '') {
  await page.goto(`./?snippet=scratchpad${query}`)
  await expect(status(page)).toHaveText('Returned') // it runs when it is opened
}

// ---- snippets

test('the first visit shows the first snippet, which has run', async ({ page }) => {
  await page.goto('./')
  await expect(snippet(page, 'Hello, world')).toHaveAttribute('aria-selected', 'true')
  await expect(out(page)).toHaveText(/Hello, world\s*1 2 3/)
  await expect(status(page)).toHaveText('Returned')
  await expect(page.getByRole('article', { name: 'README' })).toContainText('defines a word')
  await expect(page).toHaveURL(/\?snippet=hello-world&target=z80$/)
})

test('an address names a snippet and a target', async ({ page }) => {
  await page.goto('./?snippet=include&target=m68k')
  await expect(out(page)).toContainText('5 squared is  25')
  await expect(target(page)).toHaveValue('m68k')
  await page.getByRole('tab', { name: 'squares.fs' }).click()
  await expect(editor(page)).toContainText(': SQUARED')
})

test('an address that names nothing says so', async ({ page }) => {
  await page.goto('./?snippet=nothing')
  await expect(page.getByRole('alert')).toContainText('There is no snippet nothing')
  await expect(snippet(page, 'Hello, world')).toHaveAttribute('aria-selected', 'true')
})

test('a folder with a README shows it alone', async ({ page }) => {
  await page.goto('./?snippet=input')
  await expect(page.getByRole('article', { name: 'README' }).getByRole('table')).toBeVisible()
  await expect(editor(page)).toHaveCount(0)
  await expect(out(page)).toHaveCount(0)
  await expect(page.getByRole('button', { name: 'Execute' })).toBeDisabled()
})

test('a click on a folder shows its README, and another closes it', async ({ page }) => {
  await page.goto('./')
  await snippet(page, 'Assembler').click()
  await expect(page.getByRole('article', { name: 'README' })).toContainText('Top of the stack')
  await expect(snippet(page, 'A CODE word')).toBeVisible()
  await snippet(page, 'Assembler').click()
  await expect(snippet(page, 'A CODE word')).toHaveCount(0)
})

test('a snippet for one target, and the target chosen before comes back', async ({ page }) => {
  await page.goto('./?snippet=hello-world&target=6502')
  await expect(status(page)).toHaveText('Returned')
  await snippet(page, 'A CODE word').click()
  await expect(target(page)).toHaveValue('z80')
  await expect(page.getByRole('alert')).toContainText('only for: Z80')
  await expect(target(page).locator('option[value=m68k]')).toBeDisabled()
  await expect(out(page)).toContainText('5050')
  await snippet(page, 'Hello, world').click()
  await expect(target(page)).toHaveValue('6502')
})

test('the tree with the keyboard', async ({ page }) => {
  await page.goto('./')
  await snippet(page, 'Hello, world').focus()
  await page.keyboard.press('ArrowDown')
  await expect(snippet(page, 'Basics')).toBeFocused()
  await page.keyboard.press('ArrowLeft')
  await expect(snippet(page, 'The stack')).toHaveCount(0)
  await page.keyboard.press('ArrowRight')
  await page.keyboard.press('ArrowRight')
  await page.keyboard.press('Enter')
  await expect(out(page)).toContainText('5 DUP . .')
})

test('edits of a snippet: a question before they are lost', async ({ page }) => {
  await page.goto('./')
  await write(page, ': MAIN 7 . ;')
  await expect(out(page)).toHaveText('7')
  await snippet(page, 'INCLUDE').click()
  await page.getByRole('button', { name: 'Keep editing' }).click()
  await expect(editor(page)).toHaveText(': MAIN 7 . ;')
  await snippet(page, 'INCLUDE').click()
  await page.getByRole('button', { name: 'Discard changes' }).click()
  await expect(out(page)).toContainText('squared')
  await snippet(page, 'Hello, world').click()
  await expect(editor(page)).toContainText('Hello, world')
})

test('the question asked again while it fades out can be answered', async ({ page }) => {
  await page.goto('./')
  await expect(status(page)).toHaveText('Returned')
  await write(page, ': MAIN 7 . ;')
  // slow the fades down, the overlay's less than the dialog's: it leaves first, and comes back last
  await page.addStyleTag({ content: '[data-slot$=overlay] { animation-duration: 50ms !important } [role=alertdialog] { animation-duration: 1500ms !important }' })
  await snippet(page, 'INCLUDE').click()
  await page.getByRole('button', { name: 'Keep editing' }).click()
  await expect(page.locator('[data-slot$=overlay]')).toHaveCount(0)
  await snippet(page, 'INCLUDE').click({ force: true })
  await page.getByRole('button', { name: 'Discard changes' }).click({ timeout: 8000 })
  await expect(out(page)).toContainText('squared')
})

test('the scratchpad is kept: after a second, when it is left, when the page is reloaded', async ({ page }) => {
  await scratchpad(page)
  await write(page, ': MAIN 11 . ;')
  await snippet(page, 'Hello, world').click()
  await expect(out(page)).toContainText('Hello, world')
  await snippet(page, 'Scratchpad').click()
  await expect(editor(page)).toHaveText(': MAIN 11 . ;')
  await write(page, ': MAIN 12 . ;')
  await page.reload()
  await expect(editor(page)).toHaveText(': MAIN 12 . ;')
  await expect(out(page)).toHaveText('12')
})

test('typing while the page loads does not mix two texts', async ({ page }) => {
  await page.goto('./?snippet=scratchpad', { waitUntil: 'commit' })
  await write(page, ': MAIN 5 . ;')
  await expect(out(page)).toHaveText('5')
  await expect(editor(page)).toHaveText(': MAIN 5 . ;')
})

// ---- compiles

test('an error: on its line, in the console, and in place of the assembly', async ({ page }) => {
  await scratchpad(page)
  await write(page, ': MAIN\n  FOO ;')
  await expect(status(page)).toHaveText('Does not compile')
  await expect(page.locator('.cm-lintRange-error')).toHaveText('FOO')
  const message = page.getByRole('button', { name: 'main.fs:2:3: error: undefined word FOO' })
  await message.click()
  await expect(editor(page)).toBeFocused()
  await page.getByRole('tab', { name: 'Assembly' }).click()
  const errors = page.getByRole('region', { name: 'Errors' })
  await expect(errors).toContainText('The program does not compile.')
  await expect(page.locator('.cm-content[aria-label=Assembly]')).toBeHidden()
  await errors.getByRole('button', { name: 'main.fs:2:3: error: undefined word FOO' }).click()
  await expect(editor(page)).toBeFocused()
  await write(page, ': MAIN 3 . ;')
  await expect(errors).toHaveCount(0)
  await expect(await assembly(page)).toContainText('w_main')
  await expect(page.locator('.cm-lintRange-error')).toHaveCount(0)
})

test('an error leaves the assembly where it was scrolled', async ({ page }) => {
  await scratchpad(page)
  await write(page, ': MAIN 3 . ;')
  await assembly(page)
  const scroller = page.locator('.cm-scroller:has([aria-label=Assembly])')
  const top = () => scroller.evaluate((e) => Math.round(e.scrollTop))
  await scroller.evaluate((e) => (e.scrollTop = 300))
  await write(page, ': MAIN 3 . FOO ;')
  await expect(page.getByRole('region', { name: 'Errors' })).toBeVisible()
  await write(page, ': MAIN 3 . ;')
  await expect(page.getByRole('region', { name: 'Errors' })).toHaveCount(0)
  expect(await top()).toBe(300)
})

test('an error in the assembly of a CODE word: on its line, and a click goes there', async ({ page }) => {
  await scratchpad(page)
  await write(page, ': BAD ( -- ) CODE ( -- )\n  frob hl\n  END-CODE ;\n: MAIN BAD ;')
  await expect(page.locator('.cm-lintRange-error')).toHaveText('frob')
  await page.getByRole('tab', { name: 'Assembly' }).click()
  await page.getByRole('region', { name: 'Errors' }).getByRole('button', { name: /^main.fs:2: error: .*FROB/ }).click()
  await expect(editor(page)).toBeFocused()
})

test('an error in an included file is on its tab', async ({ page }) => {
  await page.goto('./?snippet=include')
  await page.getByRole('tab', { name: 'squares.fs' }).click()
  await write(page, ': SQUARED DUP BAR ;')
  await page.getByRole('tab', { name: 'main.fs' }).click()
  await expect(page.getByRole('tab', { name: 'squares.fs' }).getByLabel('with errors')).toBeVisible()
  await page.getByRole('button', { name: 'squares.fs:1:15: error: undefined word BAR' }).click()
  await expect(page.locator('.cm-lintRange-error')).toHaveText('BAR')
})

test('without Auto Execute, the assembly follows the text and the target, and nothing runs', async ({ page }) => {
  await scratchpad(page)
  await auto(page).uncheck()
  await page.getByRole('button', { name: 'Clear' }).click()
  const asm = await assembly(page)
  await write(page, ': MAIN 12345 . ;')
  await expect(asm).toContainText('12345')
  await target(page).selectOption('6502')
  await expect(asm).toContainText('MOS 6502')
  await expect(status(page)).toHaveText('Ready')
  await page.getByRole('tab', { name: 'Console' }).click()
  await expect(out(page)).toHaveText('')
  await execute(page)
  await expect(out(page)).toHaveText('12345')
})

test('Execute right after an edit runs the new text', async ({ page }) => {
  await scratchpad(page)
  await auto(page).uncheck()
  await write(page, ': MAIN 21 . ;')
  await page.keyboard.press('ControlOrMeta+Enter')
  await expect(out(page)).toHaveText('21')
  await expect(editor(page)).toHaveText(': MAIN 21 . ;')
})

test('an option changes the assembly', async ({ page }) => {
  await scratchpad(page)
  await page.getByRole('button', { name: 'Options' }).click()
  await page.getByRole('menuitemradio', { name: 'None' }).click()
  await page.keyboard.press('Escape')
  const asm = await assembly(page)
  await expect(asm).toContainText('forth_start:')
  await expect(asm).not.toContainText('." Hello" CR ;')
})

// ---- runs

test('a search in the assembly: the matches, the next one, closed with Escape', async ({ page }) => {
  await page.goto('./')
  const asm = await assembly(page)
  await expect(asm).toContainText('w_main')
  await asm.press('ControlOrMeta+f')
  const find = page.getByRole('textbox', { name: 'Find' })
  await expect(find).toBeFocused()
  await find.pressSequentially('w_main')
  await expect(page.locator('.cm-searchMatch').first()).toBeVisible()
  await page.getByRole('button', { name: 'next', exact: true }).click()
  await expect(page.locator('.cm-searchMatch-selected')).toHaveText('w_main')
  await expect(find).toBeFocused()
  await page.keyboard.press('Escape')
  await expect(find).toHaveCount(0)
})

test('a program that asks for a name and a key', async ({ page }) => {
  await page.goto('./?snippet=hello-you')
  await expect(status(page)).toHaveText('Waiting for a key')
  await page.getByRole('button', { name: /waits for a key/ }).click()
  await page.keyboard.type('Bobx')
  await page.keyboard.press('Backspace')
  await page.keyboard.press('Enter')
  await expect(out(page)).toContainText('Hello Bob!')
  await page.keyboard.type('A')
  await expect(out(page)).toContainText('Press a key: A is 65')
  await expect(status(page)).toHaveText('Returned')
})

for (const name of ['z80', 'ez80', 'm68k', 'lh5801', '6502', '6809', '8086', 'hd61700'])
  test(`a key and Stop on ${name}`, async ({ page }) => {
    await scratchpad(page, `&target=${name}`)
    await write(page, ': MAIN KEY . BEGIN AGAIN ;')
    await expect(status(page)).toHaveText('Waiting for a key')
    await execute(page) // which gives the keyboard to the program
    await expect(status(page)).toHaveText('Waiting for a key')
    await page.keyboard.type('A')
    await expect(out(page)).toHaveText(/^65/)
    await expect(status(page)).toHaveText('Running')
    await expect(page.locator('footer')).toContainText(/\d,\d{3},\d{3} cycles/)
    await page.keyboard.press('ControlOrMeta+.')
    await expect(status(page)).toHaveText('Stopped')
  })

test('Stop ends a program that prints without end, and the page stays responsive', async ({ page }) => {
  await scratchpad(page)
  await write(page, ': MAIN 0 BEGIN DUP . 1+ AGAIN ;')
  await expect(status(page)).toHaveText('Running')
  await page.waitForTimeout(1500)
  const start = Date.now()
  await stop(page)
  await expect(status(page)).toHaveText('Stopped')
  expect(Date.now() - start).toBeLessThan(5000)
  expect((await out(page).textContent())!.length).toBeLessThan(260_000)
})

test('Stop ends an endless compile', async ({ page }) => {
  await scratchpad(page)
  await write(page, ': X BEGIN AGAIN ; X : MAIN ;')
  await expect(status(page)).toHaveText('Compiling')
  await page.waitForTimeout(300)
  await stop(page)
  await expect(status(page)).toHaveText('Stopped while compiling')
  await write(page, ': MAIN 1 . ;')
  await expect(out(page)).toHaveText('1')
})

test('a run replaced by another prints nothing more, and the editor keeps the keyboard', async ({ page }) => {
  await scratchpad(page)
  await write(page, ': MAIN BEGIN ." old " AGAIN ;')
  await expect(out(page)).toContainText('old')
  await write(page, ': MAIN ." new" ;')
  await expect(status(page)).toHaveText('Returned')
  await expect(out(page)).toHaveText('new')
  await expect(editor(page)).toBeFocused()
})

test('Preserve Console and Clear', async ({ page }) => {
  await scratchpad(page)
  await write(page, ': MAIN 1 . CR ;')
  await expect(out(page)).toHaveText('1')
  await page.getByLabel('Preserve Console').check()
  await execute(page)
  await expect(out(page)).toHaveText(/1\s+1/)
  await page.getByRole('button', { name: 'Clear' }).click()
  await expect(out(page)).toHaveText('')
})

test('Execute shows the console, and gives it the keyboard', async ({ page }) => {
  await scratchpad(page)
  await write(page, ': MAIN KEY . ;')
  await assembly(page)
  await expect(status(page)).toHaveText('Waiting for a key')
  await execute(page)
  await page.keyboard.type('B')
  await expect(out(page)).toHaveText('66')
})

// ---- the page

test('the settings are kept', async ({ page }) => {
  await scratchpad(page)
  await target(page).selectOption('8086')
  await auto(page).uncheck()
  await page.getByRole('button', { name: 'Dark theme' }).click()
  await page.goto('./')
  await expect(target(page)).toHaveValue('8086')
  await expect(auto(page)).not.toBeChecked()
  await expect(page.locator('html')).toHaveClass('dark')
})

test('a narrow screen shows one part at a time', async ({ page }) => {
  await page.setViewportSize({ width: 390, height: 780 })
  await page.goto('./')
  await page.getByRole('tab', { name: 'Snippets' }).click()
  await snippet(page, 'Hello, you').click()
  await expect(editor(page)).toBeVisible()
  await execute(page)
  await expect(out(page)).toBeVisible()
  await expect(status(page)).toHaveText('Waiting for a key')
  await page.keyboard.type('Al\r')
  await expect(out(page)).toContainText('Hello Al!')
  for (const width of [320, 390]) {
    await page.setViewportSize({ width, height: 780 })
    expect(await page.evaluate(() => document.documentElement.scrollWidth)).toBe(width)
  }
  await page.getByRole('tab', { name: 'Code' }).click()
  await write(page, ': MAIN FOO ;')
  await page.getByRole('tab', { name: 'Results' }).click()
  await page.getByRole('button', { name: /undefined word FOO/ }).click()
  await expect(editor(page)).toBeFocused()
})

test('the page with the keyboard alone', async ({ page }) => {
  await scratchpad(page)
  await editor(page).focus()
  await page.keyboard.press('ControlOrMeta+a')
  await page.keyboard.type(': MAIN KEY . ;')
  await expect(status(page)).toHaveText('Waiting for a key')
  await page.keyboard.press('ControlOrMeta+Enter')
  await page.keyboard.type('C')
  await expect(out(page)).toHaveText('67')
  // Tab indents in the editor, and leaves it after Escape
  await editor(page).focus()
  await page.keyboard.press('Home')
  await page.keyboard.press('Tab')
  await expect(editor(page)).toBeFocused()
  await page.keyboard.press('Escape')
  await page.keyboard.press('Tab')
  await expect(editor(page)).not.toBeFocused()
})

test('a divider moves with the keyboard, and stays where it was put', async ({ page }) => {
  await page.goto('./')
  const tree = page.getByRole('tree')
  const width = async () => Math.round((await tree.boundingBox())!.width)
  const before = await width()
  await page.getByRole('separator').first().focus()
  for (let i = 0; i < 3; i++) await page.keyboard.press('ArrowRight')
  await expect.poll(width).toBeGreaterThan(before + 20)
  const after = await width()
  await page.waitForTimeout(300)
  await page.reload()
  await expect.poll(async () => Math.abs((await width()) - after)).toBeLessThan(3)
})

test('About gives the licences', async ({ page }) => {
  await page.goto('./')
  await page.getByRole('button', { name: 'About' }).click()
  const about = page.getByRole('dialog')
  await expect(about).toContainText(/pkforth \d+\.\d+\.\d+/)
  for (const [link, texts] of [
    ['the programs and the style', ['Philippe Riand', 'Robert van Engelen', 'Karl Stenerud', 'John R. Hauser', 'Peter Trauner', 'musl', 'shadcn', 'Tailwind']],
    ['the JavaScript packages', ['react', 'codemirror', 'lucide', 'radix']],
  ] as const) {
    const response = await page.request.get((await about.getByRole('link', { name: link }).getAttribute('href'))!)
    expect(response.ok()).toBe(true)
    const text = await response.text()
    for (const t of texts) expect(text).toContain(t)
  }
  await page.keyboard.press('Escape')
  await expect(about).toHaveCount(0)
  await expect(page.getByRole('button', { name: 'About' })).toBeFocused()
})

for (const colorScheme of ['light', 'dark'] as const)
  test(`no accessibility fault that axe finds, ${colorScheme}`, async ({ page }) => {
    await page.emulateMedia({ colorScheme, reducedMotion: 'reduce' })
    const faults: string[] = []
    const check = async (where: string) => {
      const { violations } = await new AxeBuilder({ page }).disableRules('region').analyze() // a menu is at the end of the page
      for (const v of violations) for (const n of v.nodes) faults.push(`${where}: ${v.id}: ${n.target} ${n.any[0]?.message ?? v.help}`)
    }
    await page.goto('./?snippet=a-code-word')
    await expect(out(page)).toContainText('5050')
    await check('a snippet')
    await assembly(page)
    await check('its assembly')
    await (await assembly(page)).press('ControlOrMeta+f')
    await page.getByRole('textbox', { name: 'Find' }).pressSequentially('rt_')
    await page.keyboard.press('Enter')
    await expect(page.locator('.cm-searchMatch-selected')).toHaveCount(1)
    await check('a search in the assembly')
    await page.keyboard.press('Escape')
    await editor(page).press('ControlOrMeta+f')
    await expect(page.getByRole('textbox', { name: 'Replace' })).toBeVisible()
    await check('a search in the program')
    await page.keyboard.press('Escape')
    await page.goto('./?snippet=input')
    await expect(page.getByRole('table')).toBeVisible()
    await check('a folder')
    await scratchpad(page)
    await write(page, ': MAIN\n FOO ;')
    await expect(status(page)).toHaveText('Does not compile')
    await check('an error')
    await page.getByRole('tab', { name: 'Assembly' }).click()
    await expect(page.getByRole('region', { name: 'Errors' })).toBeVisible()
    await check('an error, in place of the assembly')
    await page.getByRole('tab', { name: 'Console' }).click()
    await page.getByRole('button', { name: 'About' }).click()
    await expect(page.getByRole('dialog')).toBeVisible()
    await page.waitForTimeout(300)
    await check('About')
    await page.keyboard.press('Escape')
    await write(page, ': MAIN KEY . ;')
    await expect(page.getByRole('button', { name: /waits for a key/ })).toBeVisible()
    await page.setViewportSize({ width: 390, height: 780 })
    await page.getByRole('button', { name: 'Options' }).click()
    await expect(page.getByRole('menu')).toBeVisible()
    await page.waitForTimeout(300)
    await check('the options, narrow')
    expect(faults).toEqual([])
  })

test('a phone: tap, type in the console, tap an error', async ({ browser, browserName, baseURL }) => {
  test.skip(browserName === 'firefox', 'Playwright has no phone for Firefox')
  const context = await browser.newContext({ ...devices['iPhone 15'], baseURL })
  const page = await context.newPage()
  await page.goto('./?snippet=hello-you')
  await page.getByRole('tab', { name: 'Results' }).tap()
  await page.getByRole('button', { name: /waits for a key/ }).tap()
  await page.keyboard.type('Al\r')
  await expect(out(page)).toContainText('Hello Al!')
  await page.getByRole('tab', { name: 'Code' }).tap()
  await write(page, ': MAIN FOO ;')
  await page.getByRole('tab', { name: 'Results' }).tap()
  await page.getByRole('button', { name: /undefined word FOO/ }).tap()
  await expect(editor(page)).toBeFocused()
  await context.close()
})
