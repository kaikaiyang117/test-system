import type { VariantValue } from '@/types/tree'

const PTYPE_MAP: Record<number, string> = {
  1: 'Integer',
  2: 'Double',
  3: 'String',
  4: 'Boolean',
  5: 'Pointer',
  6: 'Array',
  7: 'Vector'
}

export function unwrapVariant(val: VariantValue | null | undefined): string {
  if (val === null || val === undefined) return 'null'
  if (typeof val !== 'object') return String(val)
  if (!('value' in val)) return '?'

  if (!val.typePtr) {
    const inner = val.value
    if (inner === null || inner === undefined) return 'null'
    if (Array.isArray(inner)) {
      return '[' + inner.map((v: any) => unwrapVariant(v)).join(', ') + ']'
    }
    if (typeof inner === 'object') {
      return JSON.stringify(inner)
    }
    return String(inner)
  }

  const ptype = val.typePtr.type
  if ([1, 2, 3, 4, 5].includes(ptype)) {
    return String(val.value)
  }
  if (ptype === 6) {
    if (Array.isArray(val.value)) {
      return '[' + val.value.map((v: any) => unwrapVariant(v)).join(', ') + ']'
    }
    return JSON.stringify(val.value)
  }
  if (ptype === 7) {
    const names = val.value?.names ?? {}
    const values = val.value?.values ?? []
    const entries = Object.entries(names) as [string, number][]
    entries.sort((a, b) => a[1] - b[1])
    const parts = entries.map(([name, idx]) => name + ':' + (idx < values.length ? unwrapVariant(values[idx]) : '?'))
    return '{' + parts.join(', ') + '}'
  }
  return String(val.value)
}

export function getVariantType(val: VariantValue | null | undefined): string {
  if (!val || !val.typePtr) return 'Unknown'
  return PTYPE_MAP[val.typePtr.type] || ('#' + val.typePtr.type)
}

export function isAppAgentLayer(layer: string): boolean {
  return layer === '应用智能体' || layer === '平台智能体'
}

export function filterAppAgentsOnly(agents: any[]): any[] {
  return agents.filter(a => isAppAgentLayer(a.layer))
}
