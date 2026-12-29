// The site as it is published: the documentation at its root, and the playground in it.
import { expect, test } from '@playwright/test'

test('the documentation is at the root, with a link to the playground', async ({ request }) => {
  const home = await request.get('/pocketkit/')
  expect(await home.text()).toContain('$docsify')
  for (const page of ['README.md', 'pkforth/00-introduction.md', 'g850/00-introduction.md', 'platforms/README.md', 'processors/README.md', 'cli/README.md'])
    expect((await request.get(`/pocketkit/${page}`)).ok(), page).toBe(true)
  const sidebar = await (await request.get('/pocketkit/_sidebar.md')).text()
  expect(sidebar).toContain('(https://monflabs.github.io/pocketkit/playground/)')
})
