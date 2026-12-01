import { computed, type WritableComputedRef } from "vue";
import type { AppSettings, SettingKey } from "../../domain/settings";
import { useApp } from "./use-app";

/** Two-way bridge between a settings field and the application service. */
export function useSetting<K extends SettingKey>(key: K): WritableComputedRef<AppSettings[K]> {
  const { controller, state } = useApp();
  return computed({
    get: () => state.value.settings[key],
    set: (value) => {
      controller.setSetting(key, value);
    },
  });
}

type NumericKey = { [K in SettingKey]: AppSettings[K] extends number ? K : never }[SettingKey];

/** Numeric settings exposed as strings for <select> elements. */
export function useNumericSetting(key: NumericKey): WritableComputedRef<string> {
  const { controller, state } = useApp();
  return computed({
    get: () => String(state.value.settings[key]),
    set: (value) => {
      controller.setSetting(key, Number(value));
    },
  });
}
