// Commands that make and maintain a project: new, add, examples, refresh.
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { VERSION, fail, exists, mkdirp, rel } from "../core/util.mjs";
import * as project from "../core/project.mjs";
import * as manifest from "../core/manifest.mjs";
import { target } from "../targets/index.mjs";

function report(res, what) {
    const parts = [`${res.written.length} written`];
    if (res.same.length) parts.push(`${res.same.length} unchanged`);
    if (res.kept.length) parts.push(`${res.kept.length} kept`);
    console.log(`  ${what}: ${parts.join(", ")}`);
    for (const k of res.kept) console.log(`    kept ${k} (changed by you): the new version is ${k}.new`);
}

export function cmdNew(args, opts) {
    const dir = args[0];
    if (!dir) fail("usage: pocket new DIR [--target g850] [--lang forth|asm] [--example NAME] [--no-agents] [--no-git]");
    const t = target(opts.target || "g850");
    const lang = opts.lang || t.defaults.lang;
    if (!["forth", "asm"].includes(lang)) fail("--lang is forth or asm");
    const root = path.resolve(dir);
    if (exists(path.join(root, project.CONFIG))) fail(`${rel(root)} is already a project`);
    if (exists(root) && fs.readdirSync(root).length && !opts.force) fail(`${rel(root)} is not empty (--force to use it anyway)`);
    mkdirp(path.join(root, "src"));
    const base = path.basename(root).toLowerCase().replace(/[^a-z0-9_-]/g, "_") || "main";
    const ext = lang === "asm" ? ".asm" : ".fs";
    let main = `src/main${ext}`;
    if (opts.example) {
        const ex = findExample(t, opts.example);
        main = `src/${ex.name}${path.extname(ex.path)}`;
        fs.copyFileSync(ex.path, path.join(root, main));
    } else {
        fs.writeFileSync(path.join(root, main), t.source(lang, base, main));
    }
    const cfg = { target: t.name, main, org: t.defaults.org, pkforth: [], test: { user: t.defaults.testUser },
                  run: { user: t.defaults.runUser }, serial: { port: null, baud: 1200, flow: true }, pocketdev: VERSION };
    project.save(root, cfg);
    if (!exists(path.join(root, ".gitignore"))) fs.writeFileSync(path.join(root, ".gitignore"), t.gitignore());
    console.log(`Created ${rel(root)} for the ${t.title} (${lang}): ${main}`);
    report(manifest.install(root, t.files(["inc"])), "inc/");
    report(manifest.install(root, t.files(["docs"])), ".pocket/ (the guide and pkforth's docs)");
    if (opts.agents !== false) report(manifest.install(root, t.files(["agents"])), "AGENTS.md, CLAUDE.md, .claude/skills/");
    if (opts.git !== false && !exists(path.join(root, ".git"))) {
        const g = spawnSync("git", ["init", "-q"], { cwd: root });
        if (g.status === 0) console.log("  git: initialized");
    }
    console.log(`\nNext:\n  cd ${rel(root)}\n  pocket setup        # once per computer: the ROM image and the emulator\n  pocket test         # build ${main} and run its test on the real ROM\n  pocket run          # open it in g800`);
}

export function findExample(t, nameArg) {
    const all = t.examples();
    const n = nameArg.toLowerCase().replace(/\.(fs|asm)$/, "");
    const exact = all.filter((e) => e.name.toLowerCase() === n);
    if (exact.length) return exact[0];
    const start = all.filter((e) => e.name.toLowerCase().startsWith(n));
    if (start.length === 1) return start[0];
    if (start.length > 1) fail(`${JSON.stringify(nameArg)} could be: ${start.slice(0, 20).map((e) => e.name).join(" ")}`);
    fail(`no example ${JSON.stringify(nameArg)} (pocket examples list)`);
}

export function cmdAdd(args, opts) {
    const p = project.load();
    const t = target(p.cfg.target);
    const nm = args[0];
    if (!nm || !/^[A-Za-z0-9_-]+$/.test(nm)) fail("usage: pocket add NAME [--asm|--forth]  (NAME: letters, digits, _ and -)");
    const lang = opts.asm ? "asm" : opts.forth ? "forth" : /\.asm$/.test(p.cfg.main) ? "asm" : "forth";
    const file = `src/${nm}${lang === "asm" ? ".asm" : ".fs"}`;
    if (exists(p.file(file))) fail(`${file} exists`);
    mkdirp(p.file("src"));
    fs.writeFileSync(p.file(file), t.source(lang, nm, file));
    console.log(`Created ${file}: pocket test ${file}`);
}

export function cmdExamples(args, opts) {
    const sub = args[0] || "list";
    const t = target(project.maybeLoad()?.cfg.target || "g850");
    const all = t.examples().filter((e) => (opts.asm ? e.lang === "asm" : opts.forth ? e.lang === "forth" : true));
    if (sub === "list") {
        for (const lang of ["forth", "asm"]) {
            const xs = all.filter((e) => e.lang === lang);
            if (!xs.length) continue;
            console.log(lang === "forth" ? "Forth applications:" : `\nAssembly examples (${xs.length}), by prefix: exd_ display, exg_ graphics/editor, exk_ keys, exn_ numbers, exs_ system, exf_ files, exm_ macros, exi_ interpreter:`);
            for (const e of xs) console.log(`  ${e.name.padEnd(14)} ${e.summary.length > 62 ? e.summary.slice(0, 61) + "…" : e.summary}`);
        }
        console.log("\npocket examples add NAME…  copies them into examples/ (with --all: every one shown)");
        return;
    }
    if (sub !== "add") fail("usage: pocket examples [list | add NAME… | add --all] [--asm|--forth]");
    const p = project.load();
    const pick = opts.all ? all : args.slice(1).map((n) => findExample(t, n));
    if (!pick.length) fail("usage: pocket examples add NAME…  (or --all)");
    mkdirp(p.file("examples"));
    for (const e of pick) {
        const to = p.file("examples", path.basename(e.path));
        if (exists(to) && !opts.force) { console.log(`  kept examples/${path.basename(e.path)} (exists; --force to replace)`); continue; }
        fs.copyFileSync(e.path, to);
        if (pick.length <= 20) console.log(`  examples/${path.basename(e.path)}`);
    }
    if (pick.length > 20) console.log(`  ${pick.length} examples in examples/`);
    console.log("pocket test examples/NAME runs one; pocket run examples/NAME opens it in g800.");
}

export function cmdRefresh(args, opts) {
    const p = project.load();
    const t = target(p.cfg.target);
    console.log(`Refreshing ${rel(p.root)} from @pocketkit/cli ${VERSION}:`);
    report(manifest.install(p.root, t.files(["inc"]), { force: opts.force }), "inc/");
    report(manifest.install(p.root, t.files(["docs"]), { force: true }), ".pocket/");
    if (opts.agents !== false) report(manifest.install(p.root, t.files(["agents"]), { force: opts.force }), "AGENTS.md, CLAUDE.md, .claude/skills/");
    if (p.cfg.pocketdev !== VERSION) { p.cfg.pocketdev = VERSION; project.save(p.root, p.cfg); }
}
