// Commands that make and maintain a project: new, add, examples, refresh.
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { VERSION, fail, exists, mkdirp, rel, invokedAs } from "../core/util.mjs";
import * as project from "../core/project.mjs";
import * as manifest from "../core/manifest.mjs";
import { target, targetFor, DEFAULT } from "../targets/index.mjs";

function report(res, what) {
    const parts = [`${res.written.length} written`];
    if (res.same.length) parts.push(`${res.same.length} unchanged`);
    if (res.kept.length) parts.push(`${res.kept.length} kept`);
    console.log(`  ${what}: ${parts.join(", ")}`);
    for (const k of res.kept) console.log(`    kept ${k} (changed by you): the new version is ${k}.new`);
}

export function cmdNew(args, opts) {
    const dir = args[0];
    if (!dir) fail("usage: pocket new DIR [--target g850] [--lang forth|asm|basic] [--example NAME] [--no-agents] [--no-git]");
    const t = target(opts.target || DEFAULT);
    let lang = opts.lang || t.defaults.lang;
    if (!(lang in t.langs)) fail(`--lang is ${Object.keys(t.langs).join(", ")}`);
    const root = path.resolve(dir);
    if (exists(path.join(root, project.CONFIG))) fail(`${rel(root)} is already a project`);
    if (exists(root) && fs.readdirSync(root).length && !opts.force) fail(`${rel(root)} is not empty (--force to use it anyway)`);
    mkdirp(path.join(root, "src"));
    const base = path.basename(root).toLowerCase().replace(/[^a-z0-9_-]/g, "_") || "main";
    let main = `src/main${t.langs[lang]}`;
    if (opts.example) {
        const found = findExamples(t, opts.example, opts.lang ? [opts.lang] : []);
        if (found.length > 1)
            fail(`${found[0].name} is an example in ${found.map((e) => e.lang).join(" and ")}: give --lang ${found[0].lang} or --lang ${found[1].lang}`);
        const ex = found[0];
        lang = ex.lang;
        main = `src/${ex.name}${path.extname(ex.path)}`;
        fs.copyFileSync(ex.path, path.join(root, main));
    } else {
        fs.writeFileSync(path.join(root, main), t.source(lang, base, main));
    }
    const cfg = { target: t.name, main, ...t.config(), pocketkit: VERSION };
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
    console.log(t.nextSteps(rel(root), main, invokedAs()));
}

/** The examples a name gives, of the languages in kinds (all if empty): a name can be an example in
 *  more than one language (sieve.fs and sieve.bas), and an extension picks one. */
export function findExamples(t, nameArg, kinds = []) {
    const ext = /\.(fs|asm|bas)$/i.exec(nameArg)?.[0].toLowerCase();
    const all = t.examples().filter((e) => (!kinds.length || kinds.includes(e.lang)) && (!ext || path.extname(e.path) === ext));
    const n = nameArg.toLowerCase().replace(/\.(fs|asm|bas)$/, "");
    const exact = all.filter((e) => e.name.toLowerCase() === n);
    if (exact.length) return exact;
    const start = all.filter((e) => e.name.toLowerCase().startsWith(n));
    const names = [...new Set(start.map((e) => e.name))];
    if (names.length === 1) return start;
    if (names.length > 1) fail(`${JSON.stringify(nameArg)} could be: ${names.slice(0, 20).join(" ")}`);
    fail(`no example ${JSON.stringify(nameArg)} (pocket examples list)`);
}

export function cmdAdd(args, opts) {
    const p = project.load();
    const t = targetFor(p, opts);
    const nm = args[0];
    if (!nm || !/^[A-Za-z0-9_-]+$/.test(nm)) fail("usage: pocket add NAME [--asm|--forth|--basic]  (NAME: letters, digits, _ and -)");
    const lang = opts.asm ? "asm" : opts.forth ? "forth" : opts.basic ? "basic"
        : Object.keys(t.langs).find((l) => p.cfg.main.endsWith(t.langs[l])) || t.defaults.lang;
    const file = `src/${nm}${t.langs[lang]}`;
    if (exists(p.file(file))) fail(`${file} exists`);
    mkdirp(p.file("src"));
    fs.writeFileSync(p.file(file), t.source(lang, nm, file));
    console.log(`Created ${file}: pocket test ${file}`);
    // pocket add makes a new program from the template; an example of that name is not copied
    const example = t.examples().find((e) => e.name.toLowerCase() === nm.toLowerCase());
    if (example)
        console.log(`\nNote: ${file} is a new program from the template, not the example ${example.name}.\n` +
                    `To copy that example, use: ${invokedAs()} examples add ${example.name}  (into examples/)`);
}

export function cmdExamples(args, opts) {
    const sub = args[0] || "list";
    const t = targetFor(project.maybeLoad(), opts);
    const only = ["asm", "forth", "basic"].filter((l) => opts[l]);
    const all = t.examples().filter((e) => !only.length || only.includes(e.lang));
    if (sub === "list") {
        let first = true;
        for (const lang of ["forth", "basic", "asm"]) {
            const xs = all.filter((e) => e.lang === lang);
            if (!xs.length) continue;
            console.log((first ? "" : "\n") + (lang === "forth" ? "Forth applications:" : lang === "basic" ? "BASIC programs:" : `Assembly examples (${xs.length}), by prefix: exd_ display, exg_ graphics/editor, exk_ keys, exn_ numbers, exs_ system, exf_ files, exm_ macros, exi_ interpreter:`));
            first = false;
            for (const e of xs) console.log(`  ${e.name.padEnd(14)} ${e.summary.length > 62 ? e.summary.slice(0, 61) + "…" : e.summary}`);
        }
        console.log("\npocket examples add NAME…  copies them into examples/ (with --all: every one shown)");
        return;
    }
    if (sub !== "add") fail("usage: pocket examples [list | add NAME… | add --all] [--asm|--forth|--basic]");
    const p = project.load();
    const pick = opts.all ? all : args.slice(1).flatMap((n) => findExamples(t, n, only));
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
    const t = targetFor(p, opts);
    console.log(`Refreshing ${rel(p.root)} from @pocketkit/cli ${VERSION}:`);
    report(manifest.install(p.root, t.files(["inc"]), { force: opts.force }), "inc/");
    const docs = t.files(["docs"]);
    report(manifest.install(p.root, docs, { force: true }), ".pocket/");
    const gone = manifest.prune(p.root, ".pocket/", docs.map((f) => f.to));
    if (gone.length) console.log(`  .pocket/: ${gone.length} removed (no longer part of this version)`);
    if (opts.agents !== false) report(manifest.install(p.root, t.files(["agents"]), { force: opts.force }), "AGENTS.md, CLAUDE.md, .claude/skills/");
    if (p.cfg.pocketkit !== VERSION) { p.cfg.pocketkit = VERSION; project.save(p.root, p.cfg); }
}
