import { inject, shallowRef, type InjectionKey, type Ref } from "vue";
import type { AppController } from "../../application/app-controller";
import type { AppState } from "../../application/ports";
import type { I18n } from "../../infrastructure/i18n";

export const APP_KEY: InjectionKey<AppController> = Symbol("batteryhub.controller");
export const I18N_KEY: InjectionKey<I18n> = Symbol("batteryhub.i18n");

export interface AppContext {
  controller: AppController;
  state: Ref<Readonly<AppState>>;
  i18n: I18n;
}

export function useApp(): AppContext {
  const controller = inject(APP_KEY);
  const i18n = inject(I18N_KEY);
  if (!controller || !i18n) throw new Error("App services were not provided");
  const state = shallowRef<Readonly<AppState>>(controller.getState());
  controller.subscribe(() => {
    state.value = controller.getState();
  });
  return { controller, state, i18n };
}
