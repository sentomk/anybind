import { execFileSync } from "node:child_process";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";

function git(...args) {
  return execFileSync("git", args, {
    encoding: "utf8",
    maxBuffer: 64 * 1024 * 1024,
  });
}

function checkStaged() {
  // --raw -z keeps paths (including spaces and newlines) separate from metadata.
  const fields = git(
    "diff",
    "--cached",
    "--raw",
    "-z",
    "--no-abbrev",
    "--find-renames",
    "--diff-filter=ACMRT",
  ).split("\0");
  const biomeFiles = [];
  const cppFiles = [];
  for (let i = 0; i < fields.length && fields[i]; ) {
    const [oldMode, newMode, before, after, status] = fields[i++]
      .slice(1)
      .split(" ");
    let path = fields[i++];
    if (status.startsWith("R") || status.startsWith("C")) path = fields[i++];
    if (!newMode.startsWith("100")) continue; // Skip symlinks and submodules.
    if (/\.(?:[cm]?[jt]s|[jt]sx|jsonc?|ya?ml)$/i.test(path)) {
      biomeFiles.push(`./${path}`);
    } else if (
      /\.(?:c|cc|cpp|cxx|h|hh|hpp|hxx|inl|ipp)$/i.test(path) &&
      before !== after
    ) {
      const ranges = [];
      if (oldMode.startsWith("100")) {
        const patch = git(
          "diff",
          "--no-color",
          "--no-ext-diff",
          "--no-textconv",
          "--unified=0",
          before,
          after,
        );
        for (const hunk of patch.matchAll(
          /^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@/gm,
        )) {
          const start = Number(hunk[1]);
          const count = Number(hunk[2] ?? 1);
          if (count > 0) ranges.push(`--lines=${start}:${start + count - 1}`);
        }
        if (!ranges.length) continue; // Deletion-only edit.
      }
      cppFiles.push({ path, ranges });
    }
  }
  if (!biomeFiles.length && !cppFiles.length) return;

  // Read both source and tool configuration from the index. This also honors
  // the temporary index Git creates for commits with explicit path arguments.
  const snapshot = mkdtempSync(join(tmpdir(), "anybind-staged-"));
  try {
    git(
      "checkout-index",
      "--all",
      `--prefix=${snapshot.replaceAll("\\", "/")}/`,
    );
    const options = { cwd: snapshot, stdio: "inherit" };
    if (biomeFiles.length) {
      const biome = resolve("node_modules/@biomejs/biome/bin/biome");
      execFileSync(
        process.execPath,
        [biome, "ci", "--no-errors-on-unmatched", ...biomeFiles],
        options,
      );
    }
    const clang = resolve(
      ".venv",
      process.platform === "win32"
        ? "Scripts/clang-format.exe"
        : "bin/clang-format",
    );
    for (const { path, ranges } of cppFiles) {
      try {
        execFileSync(
          clang,
          ["--dry-run", "--Werror", ...ranges, `./${path}`],
          options,
        );
      } catch (error) {
        error.message += `\nanybind: ${path} is not formatted. Run npm run format:cpp, then stage the result.`;
        throw error;
      }
    }
  } finally {
    rmSync(snapshot, { recursive: true, force: true });
  }
}

try {
  checkStaged();
} catch (error) {
  console.error(error.message);
  process.exitCode = 1;
}
