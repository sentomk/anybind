import { execFileSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

process.chdir(fileURLToPath(new URL("../", import.meta.url)));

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
  console.log("Developer tools installed in .venv and node_modules.");
} catch (error) {
  console.error(error.message);
  process.exitCode = 1;
}
