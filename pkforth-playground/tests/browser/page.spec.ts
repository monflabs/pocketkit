import { expect, test, type Page } from '@playwright/test'

async function execute(page: Page, source: string) {
  await page.getByLabel('Forth program').fill(source)
  await page.getByRole('button', { name: 'Execute' }).click()
}

const out = (page: Page) => page.getByLabel('Console')
const status = (page: Page) => page.getByRole('status')
const stop = (page: Page) => page.getByRole('button', { name: 'Stop' }).click()

test.beforeEach(async ({ page }) => {
  await page.goto('./')
})

test('a program that asks for a name and a key', async ({ page }) => {
  const errors: string[] = []
  page.on('pageerror', (e) => errors.push(e.message))
  await page.getByRole('button', { name: 'Execute' }).click()
  await expect(status(page)).toContainText('Waiting for input')
  await page.keyboard.type('Bobx')
  await page.keyboard.press('Backspace')
  await page.keyboard.press('Enter')
  await expect(out(page)).toContainText('Hello Bob!')
  await page.keyboard.press('A')
  await expect(out(page)).toContainText('Press a key: A is 65')
  await expect(status(page)).toContainText('returned')
  await expect(page.getByLabel('Assembly')).toContainText('rt_getkey')
  expect(errors).toEqual([])
})

for (const target of ['z80', 'ez80', 'm68k', 'lh5801', '6502', '8086', 'hd61700'])
  test(`a key and Stop on ${target}`, async ({ page }) => {
    await page.getByLabel('Target').selectOption(target)
    await execute(page, ': MAIN KEY . BEGIN AGAIN ;')
    await expect(status(page)).toContainText('Waiting')
    await page.keyboard.press('A')
    await expect(out(page)).toHaveText('65 ')
    await expect(status(page)).toContainText(/Running, \d{7,}/)
    await stop(page)
    await expect(status(page)).toContainText('stopped')
  })

test('Stop ends an endless loop, and the next program runs', async ({ page }) => {
  await execute(page, ': MAIN BEGIN AGAIN ;')
  await expect(status(page)).toContainText(/Running, \d{7,}/)
  await stop(page)
  await expect(status(page)).toContainText('stopped')
  await execute(page, ': MAIN 6 7 * . ;')
  await expect(out(page)).toHaveText('42 ')
})

test('Stop ends a program that prints without end, and the page stays responsive', async ({ page }) => {
  await execute(page, ': MAIN 0 BEGIN DUP . 1+ AGAIN ;')
  await page.waitForTimeout(1500)
  const start = Date.now()
  await stop(page)
  await expect(status(page)).toContainText('stopped')
  expect(Date.now() - start).toBeLessThan(1000)
  expect((await out(page).textContent())!.length).toBeLessThan(260_000)
})

test('Stop ends a program that waits for a key', async ({ page }) => {
  await execute(page, ': MAIN KEY . ;')
  await expect(status(page)).toContainText('Waiting')
  await stop(page)
  await expect(status(page)).toContainText('stopped')
})

test('Stop ends an endless compile', async ({ page }) => {
  await execute(page, ': X BEGIN AGAIN ; X : MAIN ;')
  await expect(status(page)).toHaveText('Compiling')
  await page.waitForTimeout(300)
  await stop(page)
  await expect(status(page)).toHaveText('stopped while compiling')
  await execute(page, ': MAIN 1 . ;')
  await expect(out(page)).toHaveText('1 ')
})

test('a run replaced by another prints nothing more', async ({ page }) => {
  await execute(page, ': MAIN BEGIN ." old " AGAIN ;')
  await expect(out(page)).toContainText('old')
  await execute(page, ': MAIN ." new" ;')
  await expect(status(page)).toContainText('returned')
  await expect(out(page)).toHaveText('new')
})

test('an error of the compiler', async ({ page }) => {
  await execute(page, ': MAIN FOO ;')
  await expect(out(page)).toContainText('main.fs:1:8: error: undefined word FOO')
})
