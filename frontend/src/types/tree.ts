export interface VariantValue {
  size?: number
  typePtr?: { type: number }
  value: any
}

export type ResourceNodeType =
  | 'ResourceObject'
  | 'Attribute'
  | 'DataTable'
  | 'AppendOnlyDataTable'
  | 'StatusDataTable'
  | 'Command'
  | 'RefNode'

export interface CommandParamSpec {
  name: string
  type: string
  default: any
  description?: string
}

export interface TreeNode {
  resourceName: string
  resourceType: ResourceNodeType
  children?: TreeNode[]
  dataType?: string
  data?: VariantValue
  readOnly?: boolean
  columns?: Record<string, string>
  rowCount?: number
  lastUpdatedMs?: number
  latestCursor?: number
  summaryOnly?: boolean
  rows?: Record<string, VariantValue>[]
  params?: Record<string, string>
  paramDefs?: CommandParamSpec[]
  description?: string
  execStatus?: string
  layer?: string
  platform?: string
  path?: string
  name?: string
  public?: boolean
  updatedAt?: number
}

export interface CallHistoryRecord {
  trace_id?: string
  node_name?: string
  resource_path?: string
  command_name?: string
  duration_ms?: number
  message?: string
  timestamp: number
  methodName: string
  agentPath: string
  agentName: string
  inputs: VariantValue[]
  outputs: VariantValue[]
  success: boolean
}
