export default {
  semi: true,
  singleQuote: false,
  trailingComma: "all",
  printWidth: 110,
  tabWidth: 2,
  useTabs: false,
  endOfLine: "lf",
  vueIndentScriptAndStyle: false,
  overrides: [
    {
      files: ["*.vue"],
      options: { printWidth: 120 },
    },
  ],
};
