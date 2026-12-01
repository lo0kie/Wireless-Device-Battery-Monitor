/** Domain model for a battery-powered device. Pure data and rules, no host or UI dependencies. */

export type DeviceKind = "mouse" | "headset" | "keyboard" | "gamepad" | "other";

export interface DeviceSnapshot {
  key: string;
  name: string;
  displayName: string;
  percent: number;
  charging: boolean;
  connected: boolean;
  asleep: boolean;
  kind: DeviceKind;
  via: string;
  hidden: boolean;
  /** 0 = disabled, -1 = use the global threshold, positive = per-device override. */
  alert: number;
  canLeft: boolean;
  canRight: boolean;
}

export type DeviceState = "charging" | "asleep" | "offline" | "low" | "normal" | "unknown";

export function deviceState(device: DeviceSnapshot, lowThreshold: number): DeviceState {
  if (!device.connected) return "offline";
  if (device.asleep) return "asleep";
  if (device.charging) return "charging";
  if (device.percent < 0) return "unknown";
  return device.percent <= lowThreshold ? "low" : "normal";
}

export function levelText(device: DeviceSnapshot): string {
  return device.percent < 0 ? "-" : `${String(device.percent)}%`;
}

export function kindIcon(kind: DeviceKind): string {
  switch (kind) {
    case "mouse":
      return "mouse";
    case "headset":
      return "headphones";
    case "keyboard":
      return "keyboard";
    case "gamepad":
      return "gamepad-2";
    case "other":
      return "battery";
  }
}

export function canMove(device: DeviceSnapshot, direction: "left" | "right"): boolean {
  return direction === "left" ? device.canLeft : device.canRight;
}
