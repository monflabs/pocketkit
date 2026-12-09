// The per-user cache: ~/.pocketkit (or $POCKETKIT_HOME). Holds what is shared by all projects
// and is not distributable or depends on this machine: the ROM image and the RAM snapshots.
import os from "node:os";
import path from "node:path";

export function home(...p) {
    return path.join(process.env.POCKETKIT_HOME || path.join(os.homedir(), ".pocketkit"), ...p);
}
