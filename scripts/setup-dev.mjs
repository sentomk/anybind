import { execFileSync, spawnSync } from "node:child_process";
import { existsSync, readdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

process.chdir(fileURLToPath(new URL("../", import.meta.url)));

function enableHooks() {
  const setting = spawnSync("git", ["config", "--get", "core.hooksPath"], {
    encoding: "utf8",
  });
  if (setting.error) throw setting.error;
  if (setting.status === 0) {
    const path = setting.stdout.trim();
    if (path !== ".githooks") {
      console.log(
        `Keeping core.hooksPath=${path}. To use the project check, call .githooks/pre-commit from your pre-commit hook.`,
      );
    }
    return;
  }
  if (setting.status !== 1)
    throw new Error(setting.stderr || "Could not read Git configuration.");

  const dir = execFileSync("git", ["rev-parse", "--git-path", "hooks"], {
    encoding: "utf8",
  }).trim();
  if (
    existsSync(dir) &&
    readdirSync(dir).some((name) => !name.endsWith(".sample"))
  ) {
    console.log(
      `Keeping existing hooks in ${dir}. To use the project check, call .githooks/pre-commit from your pre-commit hook.`,
    );
    return;
  }
  execFileSync("git", ["config", "--local", "core.hooksPath", ".githooks"], {
    stdio: "inherit",
  });
  console.log("Enabled the project pre-commit hook.");
}

function setup() {
  const node = readFileSync(".nvmrc", "utf8").trim();
  const { packageManager } = JSON.parse(readFileSync("package.json", "utf8"));
  const npm = process.env.npm_execpath;
  if (process.versions.node !== node || !npm) {
    throw new Error(`Use Node.js ${node} and run npm run setup:dev.`);
  }
  const version = execFileSync(process.execPath, [npm, "--version"], {
    encoding: "utf8",
  }).trim();
  if (`npm@${version}` !== packageManager) {
    throw new Error(`Use ${packageManager} (found npm@${version}).`);
  }

  const windows = process.platform === "win32";
  const python = join(".venv", windows ? "Scripts/python.exe" : "bin/python");
  if (!existsSync(python)) {
    // The Windows Python launcher and POSIX python3 start a Python 3 interpreter.
    execFileSync(
      windows ? "py" : "python3",
      [...(windows ? ["-3"] : []), "-m", "venv", ".venv"],
      { stdio: "inherit" },
    );
  }
  execFileSync(
    python,
    [
      "-m",
      "pip",
      "install",
      "--only-binary=:all:",
      "-r",
      "requirements-dev.txt",
    ],
    { stdio: "inherit" },
  );
  execFileSync(process.execPath, [npm, "ci"], { stdio: "inherit" });
}

try {
  setup();
  writeFileSync(
    ".venv/anybind-node",
    `${process.execPath.replaceAll("\\", "/")}\n`,
  );
  enableHooks();
  console.log("Developer tools installed in .venv and node_modules.");
} catch (error) {
  console.error(error.message);
  process.exitCode = 1;
}
