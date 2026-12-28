// A simulator as WebAssembly: the functions of pkforth/tools/simapi.h. An instance runs one program.
import { instance, type Factory } from './compiler'

export interface SimModule {
  HEAPU8: Uint8Array<ArrayBuffer>
  UTF8ToString(p: number): string
  _malloc(size: number): number
  _sim_load(program: number, size: number): number
  _sim_run(cycles: number): number
  _sim_cycles(): number
  _sim_message(): number
  _sim_key(byte: number): number
  _sim_output_size(): number
  _sim_output(): number
}

/** why run() stopped, in the order of simapi.h */
export const enum Stop {
  Slice,
  Input,
  Output,
  Returned,
  Error,
}

export class Simulator {
  private constructor(private sim: SimModule) {}

  static async load(factory: Factory<SimModule>, module: WebAssembly.Module, bin: Uint8Array): Promise<Simulator> {
    const sim = await instance(factory, module)
    const p = sim._malloc(bin.length)
    sim.HEAPU8.set(bin, p)
    if (!sim._sim_load(p, bin.length)) throw new Error(`the program is too large for the machine: ${bin.length} bytes`)
    return new Simulator(sim)
  }

  run(cycles: number): Stop {
    return this.sim._sim_run(cycles)
  }

  get cycles(): number {
    return this.sim._sim_cycles()
  }

  get message(): string {
    return this.sim.UTF8ToString(this.sim._sim_message())
  }

  /** a key typed: false if too many wait already */
  key(byte: number): boolean {
    return this.sim._sim_key(byte) !== 0
  }

  /** what the program has printed since the last call */
  output(): Uint8Array<ArrayBuffer> {
    const n = this.sim._sim_output_size()
    const p = this.sim._sim_output()
    return this.sim.HEAPU8.slice(p, p + n)
  }
}
