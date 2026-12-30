import type { ResourceNodeType, CommandParamSpec } from '@/types/tree'

export type PlatformType = 'RPI' | 'SIM' | 'VIS' | string
export type WorkspaceTab = 'topology' | 'editor' | 'monitor' | 'reports'

export interface ClusterProfileMeta {
  id: string
  name: string
  description?: string
  cluster_config: string
  nodes_dir: string
  testcase_dir: string
  node_count?: number
  is_default?: boolean
  is_active?: boolean
}

export interface ClusterProfileDetailResponse {
  ok: boolean
  profile: ClusterProfileMeta
  cluster: Record<string, any>
  nodes: Record<string, any>[]
}

export interface HostMetrics {
  runtime_mode?: 'docker' | 'systemd' | 'process' | 'none' | string
  cpu_percent?: number
  mem_percent?: number
  mem_avail_mb?: number
  container_cpu_percent?: number
  container_mem_mb?: number
  process_cpu_percent?: number
  process_mem_mb?: number
  process_state?: string
  container_state?: string
  aux_container_state?: string
}

export interface AssemblyPresetConfig {
  id: string
  label: string
  tooltip?: string
  confirm_title?: string
  description?: string
  impact_detail?: string
  confirm_text?: string
  progress_hint?: string
  target_node: string
  command_path: string
  args?: Record<string, any>
  timeout_ms?: number
}

export interface FaultClearActionConfig {
  relative_command_path: string
}

export interface ManagedNodeStatus {
  name: string
  slug: string
  ip: string
  type: PlatformType
  role: string
  category_label?: string
  lane_color?: string
  online: boolean
  last_heartbeat_ms: number
  remote_endpoint: string
  host_metrics: HostMetrics
  config: Record<string, any>
}

export interface CompilerDiagnostic {
  line: number
  column?: number
  severity: 'error' | 'warning'
  message: string
}

export type FlowNodeKind =
  | 'stage_header'
  | 'step'
  | 'assertion'
  | 'fault'
  | 'wait'
  | 'condition'
  | 'join'
  | 'retrieve'

export type StageName = '环境准备' | '测试执行' | '环境清理' | string

export interface StepTimeWindowSpec {
  at_least_ms: number
  at_most_ms: number
  after_step_id?: string
}

export interface EventWatcherActionSpec {
  step_id: string
  name?: string
  node_name: string
  type: 'step' | 'assertion' | string
  action?: 'command' | 'wait' | 'wait_until' | string
  category?: 'command' | 'fault' | string
  path?: string
  args?: Record<string, any>
  duration_ms?: number
  timeout_ms?: number
  mode?: 'immediate' | 'within' | 'hold' | string
  within_ms?: number
  hold_ms?: number
  extended_observe_ms?: number
  condition_tree?: Record<string, any>
  condition_text?: string
  op?: string
  expected?: any
  drms_statement?: string
  time_window?: StepTimeWindowSpec
}

export interface EventWatcherSpec {
  watcher_id: string
  stage: StageName
  condition_tree?: Record<string, any>
  condition_text: string
  path?: string
  op?: string
  expected?: any
  delay_ms?: number
  max_triggers?: number
  actions: EventWatcherActionSpec[]
  _line?: number
  _col?: number
}

export interface FlowGraphNode {
  id: string
  kind: FlowNodeKind
  stage: StageName
  node_name?: string
  label: string
  x: number
  y: number
  parent_if_id?: string
  parent_if_branch?: 'then' | 'else'
  join_id?: string
  condition_id?: string
  parent_parallel_id?: string
  parent_parallel_name?: string
  parent_parallel_meta?: Record<string, any>
  spec?: Record<string, any>
}

export interface FlowGraphEdge {
  from: string
  to: string
  label?: string
}

export interface FlowGraphSpec {
  case_name: string
  _compiled_params?: Record<string, any>
  roles?: Array<Record<string, any>>
  parameters?: Array<{ name: string; value: any; kind?: string; raw_duration?: string }>
  phase_order?: string[]
  phases?: Array<Record<string, any>>
  stage_budgets?: Record<string, number>
  sampling_rules: any[]
  table_subscriptions?: Record<string, any[]>
  subscriptions_v2?: Array<Record<string, any>>
  rebind_rules?: Array<Record<string, any>>
  event_watchers?: EventWatcherSpec[]
  nodes: FlowGraphNode[]
  edges: FlowGraphEdge[]
}

export interface BranchDecisionRecord {
  condition_met: boolean
  branch: 'then' | 'else'
  edge_label: '满足' | '不满足' | string
  detail: string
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

export type VerdictCategory = 'TEST_SYSTEM_EXCEPTION' | 'SUT_VERDICT' | string

export type VerdictCode =
  | 'ENV_SETUP_FAILED'
  | 'NODE_OFFLINE'
  | 'TIMELINE_CONFLICT'
  | 'USER_CANCELLED'
  | 'PASS_ON_TIME'
  | 'FAIL_TIMEOUT_LATE'
  | 'FAIL_FUNCTIONAL'
  | 'INCONCLUSIVE_TIMING'
  | 'STIMULUS_NOT_EFFECTIVE'
  | 'INSUFFICIENT_OBSERVATION'
  | 'ITEM_NOT_EXECUTED'
  | string

export type TestItemExecStatus =
  | 'EXECUTED_AS_PLANNED'
  | 'EXECUTED_AFTER_ADJUST'
  | 'CANCELLED_WINDOW_INSUFFICIENT'
  | 'CANCELLED_PRECOND_UNMET'
  | 'EXECUTION_UNKNOWN'
  | 'STIMULUS_FAILED'
  | string

export interface TestItemOutcomeRecord {
  item_id: string
  item_name: string
  optional_flag?: boolean
  exec_status: TestItemExecStatus
  stimulus_valid: boolean
  functional_pass: boolean
  timing_outcome: string
  t_in_src_ms: number
  t_out_src_ms: number
  dt_observed_ms: number
  dt_min_ms: number
  dt_max_ms: number
  biz_deadline_ms: number
  late_recovered: boolean
  detail: string
}

export interface PlanRevisionEventRecord {
  run_id?: string
  plan_revision: number
  snapshot_seq: number
  target_param?: string
  old_node?: string
  takeover_node?: string
  cancelled_shards?: string[]
  pruned_items?: string[]
  postponed_steps?: string[]
  postponed_delta_ms?: number
  reason?: string
  timestamp_ms?: number
}

export interface ActiveRunState {
  run_id?: string
  case_name?: string
  dispatch_mode?: string
  phase_order?: string[]
  plan_revision?: number
  snapshot_seq?: number
  final_snapshot_seq?: number
  max_clock_skew_ms?: number
  clock_drift_exceeded?: boolean
  sim_step_sync_ok?: boolean
  running?: boolean
  current_stage?: string
  current_step_id?: string
  verdict?: string
  verdict_category?: VerdictCategory
  verdict_code?: VerdictCode
  summary?: string
  start_epoch_ms?: number
  end_epoch_ms?: number
  duration_ms?: number
  total_steps?: number
  passed_steps?: number
  total_assertions?: number
  passed_assertions?: number
  step_statuses?: Record<string, { status: string; detail: string; updated_ms: number }>
  branch_decisions?: Record<string, BranchDecisionRecord>
  stage_statuses?: Record<string, string>
  debug?: DebugControllerState
}

export interface TestRunSummary {
  run_id: string
  case_name: string
  verdict: 'PASS' | 'FAIL' | 'ENV_ERROR' | 'CANCELLED' | 'RUNNING' | string
  verdict_category?: VerdictCategory
  verdict_code?: VerdictCode
  summary: string
  start_epoch_ms: number
  end_epoch_ms: number
  duration_ms: number
  total_steps: number
  passed_steps: number
  total_assertions: number
  passed_assertions: number
  dispatch_mode?: string
  max_clock_skew_ms?: number
  clock_drift_exceeded?: boolean
  sim_step_sync_ok?: boolean
  final_snapshot_seq?: number
  plan_revision?: number
  profile_id?: string
}

export interface ComputedMetricRecord {
  metric_name: string
  metric_value: number
  unit: string
  detail: string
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
  functional_pass?: boolean
  late_recovered?: boolean
  outcome?: string
  actual_value: string
  expected_value: string
  elapsed_ms: number
  detail: string
  timestamp_ms: number
  after_step_id?: string
  t_in_src_ms?: number
  t_in_approx_mode?: string
  first_onset_src_ms?: number
  hold_confirmed_src_ms?: number
  hold_required_ms?: number
  hold_achieved_ms?: number
  biz_deadline_ms?: number
  extended_observe_ms?: number
  center_recv_ms?: number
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

export interface TestRunDetailResponse {
  run?: TestRunSummary | null
  computed_metrics?: ComputedMetricRecord[]
  step_logs?: StepLogRecord[]
  assertion_results?: AssertionResultRecord[]
  metric_series?: MetricSeriesMeta[]
  test_item_outcomes?: TestItemOutcomeRecord[]
  table_window_summary?: Record<string, any>[]
}

export interface ResourcePathSuggestion {
  path: string
  resourceType: ResourceNodeType | 'TableQuery'
  nodeName: string
  label: string
  detail: string
  readOnly?: boolean
  dataType?: string
  paramDefs?: CommandParamSpec[]
  params?: Record<string, string>
}

export interface SwimlaneTimelineProps {
  mode: 'plan' | 'runtime'
  flowGraph?: FlowGraphSpec | null
  stepLogs?: StepLogRecord[]
  assertions?: AssertionResultRecord[]
  activeRun?: ActiveRunState | null
  runSummary?: TestRunSummary | null
  durationMs?: number
  planRevisions?: PlanRevisionEventRecord[]
}


export interface SubtreeDescriptorMeta {
  subtree_id: string
  filename: string
  domain: 'sut' | 'station' | string
  display_name: string
  mount_group: string
  description: string
  plugin_so?: string
  attribute_count: number
  table_count: number
  command_count: number
}

export interface NodeProbeResult {
  ok: boolean
  node_name: string
  slug: string
  agent_online: boolean
  ip: string
  host_ip: string
  runtime_mode: string
  plugin_so: string
  transport_mode: string
  sut_subtree_count: number
  station_subtree_count: number
  resolved_attribute_count: number
  resolved_table_count: number
  resolved_command_count: number
  warnings: string[]
  summary: string
}

export interface StnPlanStepEntry {
  step_id: string
  earliest_ms: number
  latest_ms?: number
  slack_ms?: number
  node_name?: string
  stage?: string
}

export interface StnPlanPreviewResponse {
  ok: boolean
  feasible: boolean
  solve_time_ms?: number
  diagnostics?: CompilerDiagnostic[]
  stn_plan?: Record<string, any>
  flow_graph?: FlowGraphSpec
}
