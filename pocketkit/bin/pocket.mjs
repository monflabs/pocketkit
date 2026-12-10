#!/usr/bin/env node
// pocket: create, build, test, emulate and deploy programs for pocket computers (pocketkit).
import { parseArgs } from "node:util";
import { VERSION, UserError } from "../src/core/util.mjs";
import { cmdNew, cmdAdd, cmdExamples, cmdRefresh } from "../src/commands/project.mjs";
import { cmdBuild, cmdTest, cmdRun, cmdDeploy, cmdReceive, cmdPorts, cmdWatch } from "../src/commands/program.mjs";
import { cmdSetup, cmdDoctor, cmdKeys, cmdRef, cmdClean, cmdPkforth, cmdHome } from "../src/commands/tools.mjs";

// output piped into a program that stops reading (pocket doctor | head): end quietly
for (const s of [process.stdout, process.stderr]) s.on("error", (e) => { if (e.code === "EPIPE") process.exit(0); throw e; });

const HELP = `pocket ${VERSION}: programs for the Sharp PC-G850V/VS in Z80 assembly, Forth (pkforth) or BASIC

Project
  pocket new DIR [--lang forth|asm|basic] [--example NAME] [--target g850] [--no-agents] [--no-git]
                                  a new project: pocket.json, src/, inc/, the guide, AI agent skills
  pocket add NAME [--asm|--forth|--basic]
                                  a new source file in src/, with its test lines
  pocket examples [list|add NAME…|add --all] [--asm|--forth|--basic]
                                  the kit's tested examples, copied into examples/
  pocket refresh [--force]        update inc/, .pocket/ (docs) and the agent files from this version of pocket

Programs (FILE: a .fs, .asm or .bas path, or a NAME in src/ or examples/; default: main in pocket.json)
  pocket build [FILE] [--org ADDR] [-- PKFORTH-OPTIONS]
                                  build/NAME.bin, .hex, .txt; prints the size and the USER command
                                  (.bas: the program tokenised by the ROM, and the text to send)
  pocket test [FILE…] [-v] [-a] [--user END]
                                  run on rt850 (the real ROM) and check the test lines
                                  (no FILE: main and every source with test lines)
  pocket run [FILE] [--user END] [--no-run]
                                  open the program in the g800 emulator (.bas: a program changed
                                  there is saved in build/run when the window closes)
  pocket deploy [FILE] [--port P] [--baud N] [--noflow]
                                  steps for a real machine; with --port, send it over serial
  pocket receive FILE.bas [--port P] [--baud N] [--noflow] [--force]
                                  steps for sending the machine's BASIC program; with --port, receive it
  pocket ports                    list the serial ports
  pocket watch [FILE…]            test again whenever a source changes

Tools
  pocket setup [--own-machine]    once per computer: the ROM image and the emulator's snapshots
                                  (downloading the ROM asks whether you own the machine;
                                  --own-machine says yes, without a question)
  pocket doctor                   check the tools, the ROM, the snapshots and the project
  pocket keys "TEXT"              key codes that type TEXT (for test lines; add 28 for RETURN)
  pocket ref NAME|ADDR [--all]    a ROM routine, variable or macro: its definition and its place in the guide
  pocket clean                    remove build/
  pocket pkforth -- ARGS          run the pkforth compiler itself, after the target's --target and
                                  pocket.json's "pkforth" options
  pocket home                     the folder of the ROM image and snapshots (~/.pocketkit)

In a project, the target (the pocket computer) and the tools' options come from pocket.json.
Outside a project, --target NAME picks the target (default g850; targets: g850).
`;

const OPTIONS = {
    target: { type: "string" }, lang: { type: "string" }, example: { type: "string" },
    "no-agents": { type: "boolean" }, "no-git": { type: "boolean" }, force: { type: "boolean" },
    asm: { type: "boolean" }, forth: { type: "boolean" }, basic: { type: "boolean" }, all: { type: "boolean" },
    org: { type: "string" }, user: { type: "string" }, verbose: { type: "boolean", short: "v" },
    art: { type: "boolean", short: "a" }, "no-run": { type: "boolean" },
    port: { type: "string" }, "own-machine": { type: "boolean" }, baud: { type: "string" }, noflow: { type: "boolean" },
    help: { type: "boolean", short: "h" }, version: { type: "boolean" },
};

const COMMANDS = {
    new: cmdNew, add: cmdAdd, examples: cmdExamples, refresh: cmdRefresh,
    build: cmdBuild, test: cmdTest, run: cmdRun, deploy: cmdDeploy, receive: cmdReceive, ports: cmdPorts, watch: cmdWatch,
    setup: cmdSetup, doctor: cmdDoctor, keys: cmdKeys, ref: cmdRef, clean: cmdClean, home: cmdHome,
};

async function main(argv) {
    if (argv[0] === "pkforth") return cmdPkforth(argv.slice(1)[0] === "--" ? argv.slice(2) : argv.slice(1));
    const dd = argv.indexOf("--");
    const extra = dd >= 0 ? argv.slice(dd + 1) : [];          // pkforth options after "--"
    const { values, positionals } = parseArgs({ args: dd >= 0 ? argv.slice(0, dd) : argv, options: OPTIONS, allowPositionals: true });
    if (values.version) return console.log(VERSION);
    const [cmd, ...args] = positionals;
    if (!cmd || values.help || cmd === "help") return console.log(HELP);
    const fn = COMMANDS[cmd];
    if (!fn) throw new UserError(`unknown command ${cmd} (pocket help)`);
    const opts = { ...values, agents: !values["no-agents"], git: !values["no-git"], noRun: values["no-run"], ownMachine: values["own-machine"] };
    return fn(args, opts, extra);
}

main(process.argv.slice(2)).catch((e) => {
    if (e instanceof UserError || e?.code?.startsWith?.("ERR_PARSE_ARGS")) console.error(`pocket: ${e.message}`);
    else console.error(e);
    process.exitCode = 1;
});
