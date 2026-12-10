// The targets: the pocket computers pocket makes programs for. A project's target is the "target"
// of its pocket.json; outside a project, --target picks one (g850 by default). The commands are the
// same for every target and reach the machine only through the interface below, so a new machine is
// a new folder here, with an index.mjs that exports all of REQUIRED.
//
//   name, title          the --target name, and the machine's name for messages
//   defaults             { lang, org, ... }: what pocket new uses
//   langs                { lang: extension }: the languages of pocket new --lang and pocket add
//   tools                the native tools the target uses (names in core/tools.mjs), for pocket doctor
//   tester, screenCols   where pocket test runs programs (for its summary), and the screen's width
//   docsDir, projectDocs the guide, in the package and in a project (pocket ref)
//   config()             the target's part of a new pocket.json (options of the tools, settings)
//   nextSteps(dir, main, cmd) what pocket new prints at the end; cmd: how pocket was typed (invokedAs)
//   files(groups)        the files a project gets: "inc", "docs", "agents" → [{ to, data }]
//   source(lang, name, file), gitignore(), examples()
//   incDirs(project)     the folders searched for include files
//   build(src, { project, org, extra, outDir })      → { name, base, data, org, end, forth, lines }
//   test(src, { project, user, extra, outDir })      → { fails, screen, lcd, regsLine, size, states }
//   art(lcd)             the screen as text art (pocket test -a)
//   run(src, { project, user, noRun, buildDir })     opens the program in an emulator; exit code
//   deploy(r, { arg, baud, flow })                   → { file, after, steps, sending, sent }: the steps for a
//                        real machine, and the file pocket deploy sends over serial (then the bytes of after, if any)
//   receive({ baud, flow }) (optional)               → { steps, source(buf) }: pocket receive's steps,
//                        and the source file made of what the machine sent
//   setup(opts), checks() pocket setup (opts.ownMachine: --own-machine), and pocket doctor's checks of the target's own files
//   keys(text)           key codes for test lines
//   pkforthTarget        (optional) pkforth's --target for this machine; pocket pkforth passes it
//
// Each target reads its options from pocket.json: for the g850, "pkforth" and "z80asm" are passed to
// those tools, and pkforth's --target is the target's own (an explicit one in the options is an error).
import * as g850 from "./g850/index.mjs";
import { fail } from "../core/util.mjs";

export const TARGETS = { g850 };
export const DEFAULT = "g850";

export const REQUIRED = ["name", "title", "defaults", "langs", "tools", "tester", "screenCols", "docsDir", "projectDocs",
    "config", "nextSteps", "files", "source", "gitignore", "examples", "incDirs", "build", "test", "art", "run",
    "deploy", "setup", "checks", "keys"];

export function target(name) {
    const t = TARGETS[String(name || DEFAULT).toLowerCase()];
    if (!t) fail(`unknown target ${name}: one of ${Object.keys(TARGETS).join(", ")}`);
    return t;
}

/** The target of a project (its pocket.json), else the one --target names, else the default. */
export function targetFor(p, opts = {}) {
    if (p) {
        if (!p.cfg.target) fail(`${p.root}/pocket.json has no "target"`);
        if (opts.target && opts.target.toLowerCase() !== String(p.cfg.target).toLowerCase())
            fail(`this project's target is ${p.cfg.target} (pocket.json): --target ${opts.target} does not apply here`);
        return target(p.cfg.target);
    }
    return target(opts.target);
}
