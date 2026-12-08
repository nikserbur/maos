/**
 * «Администрирование» без права MANAGE_USERS: журнал, пользователи и роли не запрашиваются
 * (сервер ответил бы 403) — экран объясняет, кому раздел доступен. С правом — обычный экран.
 */
import { afterEach, describe, expect, it, vi } from 'vitest'
import { renderToStaticMarkup } from 'react-dom/server'
import { AdminScreen } from './AdminScreen'

const withSession = (permissions: string[]) => {
  const raw = JSON.stringify({ login: 'u', role: 'r', permissions })
  vi.stubGlobal('sessionStorage', { getItem: (k: string) => (k === 'maos.session' ? raw : null) })
}

describe('AdminScreen', () => {
  afterEach(() => { vi.unstubAllGlobals() })

  it('без права управления пользователями — пояснение вместо журнала', () => {
    withSession(['READ', 'WRITE_PLAN', 'RUN_OPTIMIZE'])
    const html = renderToStaticMarkup(<AdminScreen />)
    expect(html).toContain('Раздел доступен администратору')
    expect(html).toContain('MANAGE_USERS')
  })

  it('с правом MANAGE_USERS — журнал и пользователи, без пояснения о доступе', () => {
    withSession(['READ', 'MANAGE_USERS'])
    const html = renderToStaticMarkup(<AdminScreen />)
    expect(html).not.toContain('Раздел доступен администратору')
    expect(html).toContain('adm__grid')
  })
})
