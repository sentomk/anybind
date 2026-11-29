// Checks every tracked C/C++ file with the pinned clang-format that
// npm run setup:dev installs in .venv. With --fix, formats them instead.
//
//   npm run check:format   # fails if any file differs from clang-format
//   npm run format:cpp     # rewrites the files in place

import { execFileSync, spawnSync } from "node:child_process";
import { existsSync } from "node:fs";
import { resolve } from "node:path";
import { fileURLToPath } from "node:url";

process.chdir(fileURLToPath(new URL("../", import.meta.url)));

const fix = process.argv.includes("--fix");
const clang = resolve(
  ".venv",
  process.platform === "win32"
    ? "Scripts/clang-format.exe"
    : "bin/clang-format",
);
if (!existsSync(clang)) {
  console.error(
    "anybind: run npm run setup:dev to install the pinned clang-format.",
  );
  process.exit(1);
}

const files = execFileSync(
  "git",
  [
    "ls-files",
    "-z",
    "--",
    ...["c", "cc", "cpp", "cxx", "h", "hh", "hpp", "hxx", "inl", "ipp"].map(
      (ext) => `*.${ext}`,
    ),
  ],
  { encoding: "utf8" },
)
  .split("\0")
  .filter(Boolean);

const result = spawnSync(
  clang,
  fix ? ["-i", ...files] : ["--dry-run", "--Werror", ...files],
  { stdio: "inherit" },
);
if (result.error) throw result.error;
if (result.status !== 0) {
  if (!fix) {
    console.error(
      "\nanybind: these C/C++ files are not formatted. Run npm run format:cpp to fix them.",
    );
  }
  process.exit(result.status ?? 1);
}
console.log(
  `${fix ? "Formatted" : "Checked"} ${files.length} C/C++ files with ${clang}.`,
);
