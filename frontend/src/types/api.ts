export interface ApiResponse<T = any> {
  status: number
  data: T | null
  error: string | null
}
