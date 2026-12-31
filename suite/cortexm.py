"""Runs a program for a Cortex-M3 or M4 in an emulator (unicorn) and counts the cycles the real processor would take.

unicorn executes the instructions exactly, but has no notion of time. The time comes from the tables of ARM (Cortex-M3 and
Cortex-M4 Technical Reference Manuals, "Instruction set summary"): one number for each instruction, plus a few cycles for a
branch that is taken, and one less for a read that follows another access to the memory. The memory answers in one cycle:
a flash with wait states adds to this, and is not counted. Compared with a real board: docs/timing.md.
"""
import struct

from capstone import CS_ARCH_ARM, CS_MODE_MCLASS, CS_MODE_THUMB, Cs
from elftools.elf.elffile import ELFFile
from unicorn import UC_ARCH_ARM, UC_HOOK_BLOCK, UC_HOOK_INTR, UC_MODE_MCLASS, UC_MODE_THUMB, Uc, UcError
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_SP, UC_CPU_ARM_CORTEX_M3, UC_CPU_ARM_CORTEX_M4

CPUS = {"cortex-m3": UC_CPU_ARM_CORTEX_M3, "cortex-m4": UC_CPU_ARM_CORTEX_M4}
REFILL = 2       # cycles to fill the pipeline again after a branch: 1 to 3 in the manuals
DIVIDE = 6       # sdiv, udiv: 2 to 12 in the manuals, depending on the numbers
LOADS, STORES = ("ldr", "ldrb", "ldrh", "ldrsb", "ldrsh"), ("str", "strb", "strh")
CONDITIONS = ("eq", "ne", "hs", "lo", "cs", "cc", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le")


def registers(ops):
    """How many registers a list {r4, r5, lr} holds."""
    names = ops[ops.index("{") + 1:ops.index("}")].split(",")
    n = 0
    for x in names:
        a, _, b = x.strip().partition("-")
        n += int(b.strip()[1:]) - int(a[1:]) + 1 if b else 1
    return n


def name_of(ins):
    """The instruction without its width, type, condition and "s" (sets the flags)."""
    m = ins.mnemonic.split(".")[0]
    if ins.cc not in (0, 15) and m.endswith(CONDITIONS) and m not in ("bls", "bcs", "bhs", "blt", "ble"):
        m = m[:-2]
    return m


def cost(ins, before, m4):
    """(cycles, cycles more if it jumps) of an instruction; before: the one that precedes it in the same block."""
    m, ops = name_of(ins), ins.op_str
    if m.startswith("v"):
        if m.startswith(("vldm", "vstm", "vpush", "vpop")):
            return 1 + registers(ops), 0
        if m.startswith(("vldr", "vstr")):
            return 2 + ops.startswith("d"), 0
        if m.startswith(("vdiv", "vsqrt")):
            return 14, 0
        if m.startswith(("vmla", "vmls", "vfma", "vfms", "vnmla", "vnmls", "vfnma", "vfnms")):
            return 3, 0
        if m == "vmov" and ops.count(",") > 1:
            return 2, 0
        return 1, 0
    if m.startswith(("push", "pop", "ldm", "stm")):
        return 1 + registers(ops), REFILL * ("pc" in ops)
    if m in ("ldrd", "strd"):
        return 3, 0
    if m in LOADS:
        if ops.startswith("pc"):
            return 2, REFILL
        # after another read or a write, unless its address comes from the value just read
        first = before and before.op_str.split(",")[0]
        follows = before and name_of(before) in LOADS and first not in ops[ops.index("["):].strip("[]").replace("]", "").replace(" ", "").split(",")
        return 1 if follows else 2, 0
    if m in STORES:
        return 1 if "#" in ops or ops.count(",") == 1 else 2, 0
    if m.startswith(("smull", "umull", "smlal", "umlal")):
        return 1 if m4 else 4 + (m[1:4] == "mla"), 0
    if m in ("mla", "mls"):
        return 1 if m4 else 2, 0
    if m in ("sdiv", "udiv"):
        return DIVIDE, 0
    if m in ("tbb", "tbh"):
        return 2, REFILL
    if m in ("b", "bl", "bx", "blx", "cbz", "cbnz") or m[0] == "b" and m[1:] in CONDITIONS or "pc" == ops.split(",")[0]:
        return 1, REFILL
    return 1, 0


class Machine:
    def __init__(self, elf, cpu, mhz, flash=None):
        self.uc = uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        uc.ctl_set_cpu_model(CPUS[cpu])
        self.m4, self.mhz = cpu == "cortex-m4", mhz
        self.disasm = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)
        self.disasm.detail = True
        uc.mem_map(0x08000000, 0x80000)
        uc.mem_map(0x20000000, 0x20000)
        with open(elf, "rb") as f:
            e = ELFFile(f)
            for s in e.iter_segments():
                if s["p_type"] == "PT_LOAD" and s["p_filesz"]:
                    uc.mem_write(s["p_paddr"], s.data())
            self.symbols = {s.name: (s["st_value"], s["st_size"]) for s in e.get_section_by_name(".symtab").iter_symbols()}
        self.cycles, self.blocks, self.last = 0, {}, (0, 0)
        uc.mmio_map(0x40000000, 0x1000, lambda u, a, n, d: self.cycles // (self.mhz * 1000), None, self.wait, None)  # milliseconds
        uc.mmio_map(0xE0001000, 0x1000, lambda u, a, n, d: self.cycles & 0xFFFFFFFF if a == 4 else 0, None, lambda *a: None, None)
        uc.mmio_map(0xE000E000, 0x1000, self.systick, None, lambda *a: None, None)
        uc.hook_add(UC_HOOK_BLOCK, self.block)
        self.flash = flash
        self.code, self.data = {}, {}  # caches: {address of a line: parts of 8 bytes that it holds}, oldest use first
        self.stop = None
        uc.hook_add(UC_HOOK_INTR, self.interrupt)

    def systick(self, uc, address, size, data):
        tms = self.mhz * 1000
        return {0x10: 7, 0x14: tms - 1, 0x18: tms - 1 - self.cycles % tms}.get(address, 0)

    def wait(self, uc, address, size, value, data):
        self.cycles += value * self.mhz * 1000

    def interrupt(self, uc, number, data):
        self.stop = number
        uc.emu_stop()

    def cost_of(self, address, size):
        """(cycles, more if its last instruction jumps) of a block: instructions without a jump, except the last one."""
        total = more = 0
        constants = []
        before = None
        for ins in self.disasm.disasm(bytes(self.uc.mem_read(address, size)), address):
            c, more = cost(ins, before, self.m4)
            total += c
            if "[pc" in ins.op_str:  # a constant beside the code, read from the flash
                at = (ins.address + 4 & ~3) + int((ins.op_str.split("#")[1:] or ["0"])[0].rstrip("]"), 0)
                constants += [at >> 3] + ([at + 4 >> 3] if ins.mnemonic.startswith("ldrd") or ins.op_str[0] == "d" else [])
            # a result of the FPU is ready one cycle later for the instruction that follows
            if before is not None and before.mnemonic[0] == "v" and ins.mnemonic[0] == "v" and name_of(before)[:4] not in ("vldr", "vstr", "vcmp", "vmov", "vmrs"):
                total += before.op_str.split(",")[0] in [x.strip() for x in ins.op_str.split(",")][name_of(ins)[:4] not in ("vstr", "vcmp", "vmla", "vmls", "vfma", "vfms"):]
            before = ins
        return total, more, constants

    def block(self, uc, address, size, data):
        end, more = self.last
        if address != end:
            self.cycles += more
        found = self.blocks.get((address, size))
        if found is None:
            found = self.blocks[(address, size)] = self.cost_of(address, size)
        self.cycles += found[0]
        if self.flash:
            for a in range(address >> 3, address + size + 7 >> 3):
                if self.missed(self.code, self.flash["code"], a):
                    self.cycles += self.flash["wait"]
            for a in found[2]:
                if self.missed(self.data, self.flash["data"], a):
                    self.cycles += self.flash["wait"]
        self.last = (address + size, found[1])

    @staticmethod
    def missed(cache, lines, part):
        line = part >> 2
        have = cache.pop(line, 0)
        cache[line] = have | 1 << (part & 3)
        if len(cache) > lines:
            del cache[next(iter(cache))]
        return not have >> (part & 3) & 1

    def run(self, seconds=120):
        """From the reset to the instruction bkpt."""
        sp, pc = struct.unpack("<II", self.uc.mem_read(0x08000000, 8))
        self.uc.reg_write(UC_ARM_REG_SP, sp)
        try:
            self.uc.emu_start(pc | 1, 0xFFFFFFFE, timeout=int(seconds * 1e6))
        except UcError as e:
            raise RuntimeError("%s at 0x%08x, called from 0x%08x" % (e, self.uc.reg_read(UC_ARM_REG_PC), self.uc.reg_read(UC_ARM_REG_LR))) from e
        if self.stop is None:
            raise RuntimeError("the program did not end in %d s" % seconds)
        if self.stop != 7:  # EXCP_BKPT
            raise RuntimeError("exception %d at 0x%08x" % (self.stop, self.uc.reg_read(UC_ARM_REG_PC)))

    def read(self, name):
        """The bytes of a global variable."""
        return bytes(self.uc.mem_read(*self.symbols[name]))

    def text(self, address):
        """The text at this address."""
        return bytes(self.uc.mem_read(address, 100)).split(b"\0")[0].decode()
