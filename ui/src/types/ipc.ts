export type ControllerFamily =
  | 'Xbox'
  | 'DualShock4'
  | 'DualSense'
  | 'SwitchPro'
  | 'GenericHid'
  | 'Unknown';

export type ConnectionMode = 'USB' | 'Bluetooth' | 'WirelessDongle' | 'VirtualTest' | 'Unknown';

export type ButtonId =
  | 'BTN_SOUTH'
  | 'BTN_EAST'
  | 'BTN_WEST'
  | 'BTN_NORTH'
  | 'BTN_LB'
  | 'BTN_RB'
  | 'BTN_LT'
  | 'BTN_RT'
  | 'BTN_SELECT'
  | 'BTN_START'
  | 'BTN_GUIDE'
  | 'BTN_L3'
  | 'BTN_R3'
  | 'DPAD_UP'
  | 'DPAD_DOWN'
  | 'DPAD_LEFT'
  | 'DPAD_RIGHT'
  | 'BTN_TOUCHPAD'
  | 'BTN_CAPTURE';

export interface DeviceCapabilities {
  stick_count: number;
  trigger_count: number;
  analog_triggers: boolean;
  has_dpad: boolean;
  has_gyro: boolean;
  has_accelerometer: boolean;
  has_touchpad: boolean;
  has_rumble: boolean;
  has_led: boolean;
  has_battery: boolean;
  has_adaptive_triggers: boolean;
  extra_button_count: number;
}

export interface DeviceInfo {
  id: string;
  name: string;
  family: ControllerFamily;
  connection_mode: ConnectionMode;
  vendor_id: number;
  product_id: number;
  serial_number: string;
  backend: string;
  connected: boolean;
  is_virtual: boolean;
  battery_percent: number | null;
  capabilities: DeviceCapabilities;
}

export interface LiveInputState {
  device_id: string;
  buttons_mask: number;
  pressed_buttons: ButtonId[];
  left_stick: { x: number; y: number };
  right_stick: { x: number; y: number };
  left_trigger: number;
  right_trigger: number;
  timestamp_ns: number;
  gyro?: { pitch: number; yaw: number; roll: number };
}

export interface EngineMetrics {
  report_rate_hz: number;
  avg_processing_us: number;
  max_processing_us: number;
  total_cycles: number;
  missed_cycles: number;
}

export interface EngineStatus {
  running: boolean;
  remapping_enabled: boolean;
  live_preview_enabled: boolean;
  active_profile_id: string;
  active_profile_name: string;
  active_layer_id: string;
  selected_device_id?: string;
  active_game_title?: string;
  data_dir?: string;
  virtual_backend_name: string;
  virtual_backend_available: boolean;
  virtual_backend_status: string;
  connected_device_count: number;
  metrics: EngineMetrics;
}

export interface GameEntry {
  id: string;
  title: string;
  platform: string;
  install_dir: string;
  executables: string[];
  assigned_profile_id: string;
  cover_path?: string;
  cover_data_url?: string;
}

export type FallbackPolicy = 'desktop_profile' | 'keep_last';

export type ActivatorType =
  | 'SinglePress'
  | 'Hold'
  | 'LongPress'
  | 'DoublePress'
  | 'TriplePress'
  | 'DoubleHold'
  | 'Toggle'
  | 'Turbo';

export type MouseButtonId = 'Left' | 'Right' | 'Middle' | 'X1' | 'X2';
export type ResponseCurveType = 'Linear' | 'Aggressive' | 'Smooth' | 'CustomBezier';
export type StickOutputMode = 'None' | 'VirtualStick' | 'Mouse' | 'Keyboard';

export type MacroStepType = 'KeyDown' | 'KeyUp' | 'MouseDown' | 'MouseUp' | 'Delay';

export interface MacroStep {
  type: MacroStepType;
  code: string;
  delay_ms: number;
}

export type MappingAction =
  | { type: 'None' }
  | { type: 'Key'; code: string }
  | { type: 'MouseButton'; button: MouseButtonId }
  | { type: 'VirtualButton'; button: ButtonId }
  | { type: 'LayerShift'; layer_id: string; mode: 'Hold' | 'Toggle' }
  | { type: 'Macro'; steps: MacroStep[] };

export interface ActivatorConfig {
  trigger_type: ActivatorType;
  hold_time_ms: number;
  double_press_window_ms: number;
  turbo_interval_ms: number;
  click_pulse_ms?: number;
  action: MappingAction;
}

export interface ButtonMapping {
  input: ButtonId;
  activators: ActivatorConfig[];
}

export interface StickConfig {
  inner_deadzone: number;
  outer_deadzone: number;
  sensitivity_x: number;
  sensitivity_y: number;
  invert_x: boolean;
  invert_y: boolean;
  swap_axes: boolean;
  curve_type: ResponseCurveType;
  bezier_x1: number;
  bezier_y1: number;
  bezier_x2: number;
  bezier_y2: number;
  output_mode: StickOutputMode;
  mouse_speed: number;
  key_up?: string;
  key_down?: string;
  key_left?: string;
  key_right?: string;
  key_threshold?: number;
  haptic_feedback?: boolean;
  haptic_strength?: number;
}

export interface TriggerConfig {
  inner_deadzone: number;
  outer_deadzone: number;
  digital_threshold: number;
}

export interface ProfileLayer {
  id: string;
  name: string;
  mappings: ButtonMapping[];
  sticks: {
    LEFT_STICK: StickConfig;
    RIGHT_STICK: StickConfig;
  };
  triggers: {
    LEFT_TRIGGER: TriggerConfig;
    RIGHT_TRIGGER: TriggerConfig;
  };
}

export interface Profile {
  schema_version: 1;
  id: string;
  name: string;
  game_executables: string[];
  controller_family: ControllerFamily;
  output: {
    mode: 'keyboard_mouse' | 'virtual_controller' | 'hybrid';
    virtual_type: 'None' | 'Xbox360' | 'DualShock4';
  };
  default_layer_id: string;
  layers: ProfileLayer[];
}

export interface ProfileSummary {
  id: string;
  name: string;
  controller_family: ControllerFamily;
  layer_count: number;
  mapping_count: number;
}
