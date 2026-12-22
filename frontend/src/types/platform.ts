export type PlatformType = 'RPI' | 'SIM' | 'VIS'
export type WorkspaceTab = 'topology' | 'editor' | 'reports'

export interface HostMetrics {
  cpu_percent?: number
  mem_percent?: number
  mem_avail_mb?: number
  crms_container_state?: string
  redis_container_state?: string
}

export interface ManagedNodeStatus {
  name: string
  slug: string
  ip: string
  type: PlatformType
  role: string
  online: boolean
  last_heartbeat_ms: number
  remote_endpoint: string
  host_metrics: HostMetrics
  config: Record<string, any>
}

export interface CompilerDiagnostic {
  line: number
  severity: 'error' | 'warning'
  message: string
}

export interface FlowGraphNode {
  id: string
  kind: 'stage_header' | 'step' | 'assertion' | 'fault' | 'wait'
  stage: '环境准备' | '测试执行' | '环境清理'
  node_name?: string
  label: string
  x: number
  y: number
  parent_parallel_id?: string
  parent_parallel_name?: string
  spec?: Record<string, any>
}

export interface FlowGraphEdge {
  from: string
  to: string
}

export interface FlowGraphSpec {
  case_name: string
  sampling_rules: any[]
  nodes: FlowGraphNode[]
  edges: FlowGraphEdge[]
}

export interface DebugControllerState {
  step_mode: boolean
  pause_requested?: boolean
  is_paused: boolean
  run_id: string
  stage: string
  step_id: string
  step_name: string
  breakpoints: string[]
}

export interface ActiveRunState {
  run_id?: string
  case_name?: string
  running?: boolean
  current_stage?: string
  current_step_id?: string
  verdict?: string
  summary?: string
  start_epoch_ms?: number
  end_epoch_ms?: number
  duration_ms?: number
  total_steps?: number
  passed_steps?: number
  total_assertions?: number
  passed_assertions?: number
  step_statuses?: Record<string, { status: string; detail: string; updated_ms: number }>
  stage_statuses?: Record<string, string>
  debug?: DebugControllerState
}

export interface TestRunSummary {
  run_id: string
  case_name: string
  verdict: 'PASS' | 'FAIL' | 'ENV_ERROR' | 'CANCELLED' | 'RUNNING'
  summary: string
  start_epoch_ms: number
  end_epoch_ms: number
  duration_ms: number
  total_steps: number
  passed_steps: number
  total_assertions: number
  passed_assertions: number
}

export interface StepLogRecord {
  stage: string
  step_id: string
  step_name: string
  node_name: string
  action_type: string
  target_path: string
  ok: boolean
  message: string
  start_epoch_ms: number
  end_epoch_ms: number
  duration_ms: number
  output_json: string
}

export interface AssertionResultRecord {
  stage: string
  assertion_id: string
  name: string
  mode: string
  expression: string
  passed: boolean
  actual_value: string
  expected_value: string
  elapsed_ms: number
  detail: string
  timestamp_ms: number
}

export interface MetricSeriesMeta {
  node_name: string
  metric_path: string
  sample_count: number
}

export interface MetricSamplePoint {
  node_name: string
  metric_path: string
  timestamp_ms: number
  elapsed_run_ms: number
  value_text: string
  numeric_value: number | null
}
