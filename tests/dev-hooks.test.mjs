// These integration tests use the tools installed by npm run setup:dev.
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import {
  copyFileSync,
  cpSync,
  mkdirSync,
  mkdtempSync,
  readFileSync,
  rmSync,
  symlinkSync,
  writeFileSync,
} from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { test } from "node:test";
import { fileURLToPath } from "node:url";

const root = fileURLToPath(new URL("../", import.meta.url));

test("pre-commit checks the staged snapshot and only changed C++ lines", (t) => {
  const repo = mkdtempSync(join(tmpdir(), "anybind hook test "));
  t.after(() => rmSync(repo, { recursive: true, force: true }));
  const globalConfig = join(repo, "empty.gitconfig");
  writeFileSync(globalConfig, "");
  function git(...args) {
    const result = spawnSync("git", args, {
      cwd: repo,
      encoding: "utf8",
      env: {
        ...process.env,
        GIT_CONFIG_NOSYSTEM: "1",
        GIT_CONFIG_GLOBAL: globalConfig,
      },
    });
    if (result.error) throw result.error;
    return result;
  }
  function run(...args) {
    const result = git(...args);
    assert.equal(result.status, 0, result.stderr);
    return result.stdout;
  }
  function write(path, text) {
    writeFileSync(join(repo, path), text);
  }
  run("init", "--quiet");
  run("config", "user.name", "Test");
  run("config", "user.email", "test@example.invalid");
  cpSync(join(root, ".githooks"), join(repo, ".githooks"), { recursive: true });
  mkdirSync(join(repo, "scripts"));
  for (const file of [
    "scripts/check-staged.mjs",
    ".clang-format",
    "biome.json",
    ".gitignore",
    ".gitattributes",
  ]) {
    copyFileSync(join(root, file), join(repo, file));
  }
  for (const dir of [".venv", "node_modules"]) {
    symlinkSync(join(root, dir), join(repo, dir), "junction");
  }

  const legacy = "int    legacy=0;\n\n";
  write("legacy file.cpp", legacy);
  run(
    "add",
    ".githooks",
    "scripts",
    ".clang-format",
    "biome.json",
    ".gitignore",
    ".gitattributes",
    "legacy file.cpp",
  );
  run("commit", "-qm", "fixture with pre-existing format debt");
  run("config", "core.hooksPath", ".githooks");
  // An unstaged config edit must not affect checks on the index.
  write("biome.json", "{");

  write("legacy file.cpp", `${legacy}int added = 1;\n`);
  write("example.mjs", "export const value = 1;\n");
  run("add", "legacy file.cpp", "example.mjs");
  write("legacy file.cpp", `${legacy}int    added=9;\n`);
  write("example.mjs", "export  const value=9;\n");
  run("commit", "-qm", "valid index with invalid working files");
  assert.equal(run("show", "HEAD:example.mjs"), "export const value = 1;\n");
  assert.equal(
    readFileSync(join(repo, "example.mjs"), "utf8"),
    "export  const value=9;\n",
  );

  for (const [file, clean] of [
    ["example.mjs", "export const value = 9;\n"],
    ["legacy file.cpp", `${legacy}int added = 9;\n`],
  ]) {
    run("add", file);
    write(file, clean);
    const tree = run("write-tree");
    const result = git(
      "commit",
      "-qm",
      "invalid index with a valid working file",
    );
    assert.notEqual(result.status, 0);
    assert.ok(result.stderr.includes(file), result.stderr);
    assert.equal(run("write-tree"), tree);
    assert.equal(readFileSync(join(repo, file), "utf8"), clean);
    run("restore", "--staged", "--", file);
  }
  run("mv", "legacy file.cpp", "renamed file.cpp");
  run("commit", "-qm", "rename a file with existing format debt");
});
