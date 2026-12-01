import { existsSync } from "node:fs";
import { dirname, resolve } from "node:path";
import terser from "@rollup/plugin-terser";

function extensionlessResolver() {
  return {
    name: "extensionless-resolver",
    resolveId(source, importer) {
      if (!importer || source.charAt(0) !== ".") {
        return null;
      }
      if (/\.[a-z]+$/i.test(source)) {
        return null;
      }
      const candidate = resolve(dirname(importer), source + ".js");
      return existsSync(candidate) ? candidate : null;
    },
  };
}

function config(input, file) {
  return {
    input,
    plugins: [
      extensionlessResolver(),
      terser({
        ecma: 5,
        format: { ecma: 5 },
        compress: { ecma: 5 },
        mangle: { reserved: ["DCMS"] },
      }),
    ],
    output: {
      file,
      format: "iife",
      generatedCode: "es5",
      sourcemap: false,
    },
  };
}

export default [
  config("frontend/build/app.js", "frontend/public/assets/app.js"),
  config("frontend/build/login.js", "frontend/public/assets/login.js"),
];
