import zhCN from "./locales/zh-CN.json";

/**
 * Locale registry. Only Chinese ships today; adding a language is a single entry here plus a JSON
 * file with the same keys. Missing keys always fall back to the source locale.
 */
const dictionaries = {
  "zh-CN": zhCN,
} as const;

export type LocaleCode = keyof typeof dictionaries;
export type TranslationKey = keyof (typeof dictionaries)["zh-CN"];

export interface I18n {
  readonly locale: LocaleCode;
  t(key: TranslationKey, params?: Readonly<Record<string, string | number>>): string;
}

const FALLBACK: LocaleCode = "zh-CN";

export function createI18n(requested: string): I18n {
  const locale: LocaleCode = Object.prototype.hasOwnProperty.call(dictionaries, requested)
    ? (requested as LocaleCode)
    : FALLBACK;
  const source: Readonly<Record<string, string>> = dictionaries[FALLBACK];
  const active: Readonly<Record<string, string>> = dictionaries[locale];

  return {
    locale,
    t(key, params) {
      let text = active[key] ?? source[key] ?? key;
      if (params) {
        for (const [name, value] of Object.entries(params))
          text = text.replaceAll(`{${name}}`, String(value));
      }
      return text;
    },
  };
}
