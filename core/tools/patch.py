#!/usr/bin/env python3
"""modkit/tools/patch.py: prepara uma COPIA patchada de um executavel Mach-O x86_64 para receber hooks.

O executavel original NUNCA e alterado. O que este programa faz na copia:
  1. registra a dylib do modkit com um novo load command (LC_LOAD_DYLIB) usando a folga do cabecalho;
  2. reserva uma tabela de slots (ponteiros) no fim do segmento de dados gravavel;
  3. para cada hook declarado em hooks.tsv, sobrescreve a entrada da funcao com `jmp [rip+disp]` -> slot
     (os bytes sobrescritos sao guardados no manifesto para o loader montar o trampolim da funcao original);
  4. escreve o manifesto (UUID e SHA-256 do original, endereco da tabela, lista de hooks).

Hooks so sao aceitos se os bytes sobrescritos (>= 6, alinhados a instrucao) NAO contem desvio, chamada, retorno ou
acesso relativo a RIP (nao dariam para relocar no trampolim). Sem hooks, a copia so ganha o load command.

Subcomandos:  build | verify | check-bytes
"""
import argparse, hashlib, os, shutil, struct, sys

try:
    import capstone
    from capstone import x86_const as X
except ImportError:
    capstone = None

MH_MAGIC_64 = 0xFEEDFACF
LC_SEGMENT_64, LC_UUID, LC_LOAD_DYLIB = 0x19, 0x1B, 0x0C
JMP_LEN = 6                      # FF 25 rel32
MAX_STOLEN = 32
SLOT_ALIGN = 16
DEFAULT_MAX_HOOKS = 256


class PatchError(Exception):
    pass


# ----------------------------------------------------------------------------- Mach-O
class Segment:
    def __init__(self, name, vmaddr, vmsize, fileoff, filesize, maxprot, initprot, sections):
        self.name, self.vmaddr, self.vmsize = name, vmaddr, vmsize
        self.fileoff, self.filesize, self.maxprot, self.initprot, self.sections = fileoff, filesize, maxprot, initprot, sections


class MachO:
    def __init__(self, data):
        if len(data) < 32 or struct.unpack_from("<I", data, 0)[0] != MH_MAGIC_64:
            raise PatchError("nao e um Mach-O 64 bits little-endian (universal/fat nao suportado)")
        self.data = data
        (_m, self.cputype, _s, self.filetype, self.ncmds, self.sizeofcmds, self.flags, _r) = struct.unpack_from("<8I", data, 0)
        if self.cputype != 0x01000007:
            raise PatchError("so x86_64 e suportado (cputype=0x%x)" % self.cputype)
        self.segments, self.uuid, self.dylibs = [], None, []
        off = 32
        for _ in range(self.ncmds):
            cmd, size = struct.unpack_from("<II", data, off)
            if cmd == LC_SEGMENT_64:
                name = data[off + 8:off + 24].split(b"\0")[0].decode()
                vmaddr, vmsize, fileoff, filesize, maxprot, initprot, nsects, _f = struct.unpack_from("<QQQQiiII", data, off + 24)
                secs, so = [], off + 72
                for _i in range(nsects):
                    sn = data[so:so + 16].split(b"\0")[0].decode()
                    addr, ssize, soff = struct.unpack_from("<QQI", data, so + 32)
                    secs.append((sn, addr, ssize, soff))
                    so += 80
                self.segments.append(Segment(name, vmaddr, vmsize, fileoff, filesize, maxprot, initprot, secs))
            elif cmd == LC_UUID:
                self.uuid = data[off + 8:off + 24].hex()
            elif cmd == LC_LOAD_DYLIB:
                noff = struct.unpack_from("<I", data, off + 8)[0]
                self.dylibs.append(data[off + noff:off + size].split(b"\0")[0].decode())
            off += size
        self.end_of_cmds = 32 + self.sizeofcmds
        if self.uuid is None:
            raise PatchError("executavel sem LC_UUID: nao ha como garantir que o manifesto corresponde a ele")

    def header_slack(self):
        offs = [s[3] for g in self.segments for s in g.sections if s[3] > 0]
        return (min(offs) if offs else len(self.data)) - self.end_of_cmds

    def vm_to_file(self, addr):
        for g in self.segments:
            if g.vmaddr <= addr < g.vmaddr + g.filesize and g.fileoff + (addr - g.vmaddr) < len(self.data):
                return g.fileoff + (addr - g.vmaddr)
        raise PatchError("endereco 0x%x nao tem bytes no arquivo (zero-fill ou fora dos segmentos)" % addr)

    def slot_region(self):
        """Folga no fim de um segmento de dados gravavel: (segmento, inicio, fim) em enderecos virtuais."""
        best = None
        for g in self.segments:
            if not g.name.startswith("__DATA") or not (g.initprot & 2) or not g.sections:
                continue
            end_sec = max(a + s for _n, a, s, _o in g.sections)
            start = (end_sec + SLOT_ALIGN - 1) & ~(SLOT_ALIGN - 1)
            stop = g.vmaddr + g.vmsize
            if stop > start and (best is None or (stop - start) > (best[2] - best[1])):
                best = (g.name, start, stop)
        return best


# ----------------------------------------------------------------------------- verificacao de bytes
def check_stolen(code):
    """Decide quantos bytes da entrada da funcao podem ser sobrescritos. Devolve (n_bytes, motivo_ou_None)."""
    if capstone is None:
        raise PatchError("capstone nao instalado: rode `modkit setup`")
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    md.detail = True
    taken = 0
    for ins in md.disasm(bytes(code), 0):
        grp = set(ins.groups)
        if grp & {capstone.CS_GRP_JUMP, capstone.CS_GRP_CALL, capstone.CS_GRP_RET, capstone.CS_GRP_INT,
                  capstone.CS_GRP_IRET, capstone.CS_GRP_BRANCH_RELATIVE}:
            return 0, "instrucao de desvio/chamada/retorno nos bytes a sobrescrever: %s %s" % (ins.mnemonic, ins.op_str)
        for op in ins.operands:
            if op.type == X.X86_OP_MEM and op.mem.base == X.X86_REG_RIP:
                return 0, "acesso relativo a RIP nos bytes a sobrescrever: %s %s" % (ins.mnemonic, ins.op_str)
        taken += ins.size
        if taken >= JMP_LEN:
            return taken, None
    return 0, "nao foi possivel decodificar >= %d bytes alinhados a instrucao" % JMP_LEN


# ----------------------------------------------------------------------------- relocacao (Fase 2)
REL_BRANCH_OPS = {0xE9, 0xEB, 0xE8} | set(range(0x70, 0x80))
UNSUPPORTED_REL = {0xE0, 0xE1, 0xE2, 0xE3}          # loop/loope/loopne/jrcxz: so rel8, sem forma longa equivalente


def _rel_target(ins):
    """Alvo absoluto de um desvio relativo (jmp/jcc/call rel), ou None se nao for relativo. Formas com prefixo,
    loop/jrcxz e afins sao recusadas (nao ha reescrita equivalente simples)."""
    if capstone.CS_GRP_BRANCH_RELATIVE not in ins.groups:
        return None
    b = ins.bytes
    ok = (b[0] in REL_BRANCH_OPS) or (b[0] == 0x0F and len(b) > 1 and 0x80 <= b[1] <= 0x8F)
    if not ok or b[0] in UNSUPPORTED_REL:
        raise PatchError("desvio relativo nao suportado para relocacao: %s %s (%s)" % (ins.mnemonic, ins.op_str, b.hex()))
    op = ins.operands[0]
    if op.type != X.X86_OP_IMM:
        raise PatchError("desvio relativo sem alvo imediato: %s %s" % (ins.mnemonic, ins.op_str))
    return op.imm


def plan_window(code, addr, size, md=None):
    """Planeja os bytes a sobrescrever na entrada de uma funcao em `addr` (>= JMP_LEN bytes, alinhados a instrucao).
    Devolve (n_bytes, items, terminal) onde items descreve como o trampolim reproduz cada instrucao:
      ("P", len)                       copia simples
      ("R", len, dispoff, target)      operando relativo a RIP: copia e recalcula o deslocamento
      ("J"|"C"|"K", len, target)       jmp/jcc/call relativos: reemitidos com salto absoluto
    `terminal` = a ultima instrucao encerra o fluxo (ret/jmp): o trampolim nao volta ao original.
    `size` (bytes da funcao, do indice) habilita as checagens de seguranca: janela dentro da funcao e nenhum desvio
    do resto da funcao para o meio da janela. Levanta PatchError se algo nao puder ser feito com seguranca."""
    if capstone is None:
        raise PatchError("capstone nao instalado: rode `modkit setup`")
    if md is None:
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
        md.detail = True
    items, taken, terminal, dead = [], 0, False, False
    targets = []
    bad_grp = {capstone.CS_GRP_INT, capstone.CS_GRP_IRET}
    for ins in md.disasm(bytes(code), addr):
        grp = set(ins.groups)
        if grp & bad_grp:
            raise PatchError("instrucao %s %s nao e relocavel" % (ins.mnemonic, ins.op_str))
        tgt = _rel_target(ins)
        riprel = [op for op in ins.operands if op.type == X.X86_OP_MEM and op.mem.base == X.X86_REG_RIP]
        if tgt is not None:
            kind = "K" if ins.bytes[0] == 0xE8 else ("J" if ins.bytes[0] in (0xE9, 0xEB) else "C")
            items.append((kind, ins.size, tgt))
            targets.append(tgt)
        elif riprel:
            if ins.disp_size != 4:
                raise PatchError("operando RIP-relativo sem disp32 em %s %s" % (ins.mnemonic, ins.op_str))
            items.append(("R", ins.size, ins.disp_offset, ins.address + ins.size + riprel[0].mem.disp))
        else:
            items.append(("P", ins.size))
        taken += ins.size
        flow_ends = (ins.id in (X.X86_INS_RET, X.X86_INS_JMP)) or ins.mnemonic in ("ret", "retf", "jmp")
        terminal = flow_ends
        if flow_ends and taken < JMP_LEN:
            dead = True            # precisamos roubar instrucoes alem do fim do fluxo: so e seguro com o tamanho da funcao
        if taken >= JMP_LEN:
            break
    else:
        if taken < JMP_LEN:
            raise PatchError("nao foi possivel decodificar >= %d bytes alinhados a instrucao" % JMP_LEN)
    if taken < JMP_LEN:
        raise PatchError("nao foi possivel decodificar >= %d bytes alinhados a instrucao" % JMP_LEN)
    lo, hi = addr, addr + taken
    for t in targets:
        if lo <= t < hi:
            raise PatchError("desvio dentro da propria janela sobrescrita (alvo 0x%x)" % t)
    if size is None:
        if dead:
            raise PatchError("a janela passa do fim do fluxo (ret/jmp) e o tamanho da funcao e desconhecido")
    else:
        if taken > size:
            raise PatchError("a janela (%d bytes) e maior que a funcao (%d bytes): sobrescreveria a vizinha" % (taken, size))
        # (a checagem de desvios vindos do resto da funcao e feita em scan_inbound_branches)
    return taken, items, terminal


def scan_inbound_branches(func_bytes, addr, taken, md):
    """Desvios relativos em toda a funcao cujo alvo cai em (addr, addr+taken): quebrariam o hook. Devolve a lista."""
    hits = []
    for ins in md.disasm(bytes(func_bytes), addr):
        try:
            t = _rel_target(ins)
        except PatchError:
            continue
        if t is not None and ins.bytes[0] != 0xE8 and addr < t < addr + taken:
            hits.append((ins.address, t))
    return hits


def spec_string(items, terminal):
    parts = []
    for it in items:
        if it[0] == "P":
            parts.append("P%d" % it[1])
        elif it[0] == "R":
            parts.append("R%d:%d:%x" % (it[1], it[2], it[3]))
        else:
            parts.append("%s%d:%x" % (it[0], it[1], it[2]))
    return ",".join(parts) + (";T" if terminal else "")


# ----------------------------------------------------------------------------- hooks
def load_sizes(path):
    sizes = {}
    if path and os.path.exists(path):
        with open(path, encoding="utf-8", errors="ignore") as fh:
            for line in fh:
                p = line.rstrip("\n").split("\t")
                if len(p) > 3 and p[0] != "addr":
                    try:
                        sizes[int(p[0], 16)] = int(p[3])
                    except ValueError:
                        pass
    return sizes


def load_index(path):
    names = {}
    if path and os.path.exists(path):
        with open(path, encoding="utf-8", errors="ignore") as fh:
            for line in fh:
                p = line.rstrip("\n").split("\t")
                if len(p) > 1 and p[0] != "addr":
                    try:
                        names.setdefault(p[1], int(p[0], 16))
                    except ValueError:
                        pass
    return names


def parse_hooks(path, index):
    hooks, seen = [], set()
    if not os.path.exists(path):
        return hooks
    for ln, line in enumerate(open(path, encoding="utf-8"), 1):
        line = line.split("#")[0].strip()
        if not line:
            continue
        p = line.split()
        if len(p) not in (2, 3):
            raise PatchError("%s:%d: esperado `<nome_do_hook> <endereco 0x... | nome no Ghidra> [tamanho_da_funcao]`" % (path, ln))
        name, target = p[0], p[1]
        size_override = int(p[2], 0) if len(p) == 3 else None
        if not name.replace("_", "a").isalnum() or name[0].isdigit() or len(name) > 60:
            raise PatchError("%s:%d: nome de hook invalido: %r" % (path, ln, name))
        if name in seen:
            raise PatchError("%s:%d: hook duplicado: %s" % (path, ln, name))
        seen.add(name)
        if target.lower().startswith("0x"):
            addr = int(target, 16)
        elif target in index:
            addr = index[target]
        else:
            raise PatchError("%s:%d: nao achei %r no indice de funcoes (use o endereco 0x...)" % (path, ln, target))
        hooks.append((name, addr, size_override))
    addrs = [h[1] for h in hooks]
    if len(set(addrs)) != len(addrs):
        raise PatchError("dois hooks apontam para a mesma funcao")
    return hooks


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


# ----------------------------------------------------------------------------- build
def cmd_build(a):
    orig = open(a.exe, "rb").read()
    mo = MachO(orig)
    data = bytearray(orig)
    notes = []

    # 1) load command da dylib
    dylib_path = a.dylib_install_name.encode() + b"\0"
    cmdsize = (24 + len(dylib_path) + 7) & ~7
    slack = mo.header_slack()
    if cmdsize > slack:
        raise PatchError("folga insuficiente no cabecalho: preciso de %d bytes, ha %d (recompile com -Wl,-headerpad,0x400)" % (cmdsize, slack))
    if any(data[mo.end_of_cmds:mo.end_of_cmds + cmdsize]):
        raise PatchError("a folga do cabecalho nao esta zerada: recuso sobrescrever")
    if a.dylib_install_name in mo.dylibs:
        raise PatchError("o executavel ja referencia %s: parece ja estar patchado" % a.dylib_install_name)
    lc = struct.pack("<IIIIII", LC_LOAD_DYLIB, cmdsize, 24, 2, 0x00010000, 0x00010000) + dylib_path
    lc += b"\0" * (cmdsize - len(lc))
    data[mo.end_of_cmds:mo.end_of_cmds + cmdsize] = lc
    struct.pack_into("<II", data, 16, mo.ncmds + 1, mo.sizeofcmds + cmdsize)
    notes.append("load command LC_LOAD_DYLIB %s (%d bytes; folga restante %d)" % (a.dylib_install_name, cmdsize, slack - cmdsize))

    # 2) tabela de slots
    reg = mo.slot_region()
    hooks = parse_hooks(a.hooks, load_index(a.index))
    max_hooks = a.max_hooks
    if len(hooks) > max_hooks:
        raise PatchError("%d hooks > limite %d" % (len(hooks), max_hooks))
    if reg is None or (reg[2] - reg[1]) < 8 * max_hooks:
        raise PatchError("sem espaco para %d slots no fim do segmento de dados (regiao: %s)" % (max_hooks, reg))
    seg_name, slot_base, seg_end = reg
    notes.append("tabela de slots em 0x%x (%s, %d slots, folga total %d bytes)" % (slot_base, seg_name, max_hooks, seg_end - slot_base))

    # 3) hooks
    manifest_hooks = []
    sizes = load_sizes(a.index)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    md.detail = True
    for idx, (name, addr, size_override) in enumerate(hooks):
        off = mo.vm_to_file(addr)
        size = size_override if size_override is not None else sizes.get(addr)
        try:
            stolen_n, items, terminal = plan_window(orig[off:off + MAX_STOLEN], addr, size, md)
            if size is not None:
                hits = scan_inbound_branches(orig[off:off + size], addr, stolen_n, md)
                if hits:
                    raise PatchError("desvio em 0x%x cai no meio da janela sobrescrita (alvo 0x%x)" % hits[0])
        except PatchError as e:
            raise PatchError("hook %s @0x%x recusado: %s" % (name, addr, e))
        stolen = bytes(orig[off:off + stolen_n])
        slot_addr = slot_base + 8 * idx
        rel = slot_addr - (addr + JMP_LEN)
        if not -(1 << 31) <= rel < (1 << 31):
            raise PatchError("hook %s: slot fora do alcance de rel32" % name)
        data[off:off + JMP_LEN] = b"\xFF\x25" + struct.pack("<i", rel)
        for i in range(JMP_LEN, stolen_n):
            data[off + i] = 0xCC
        plain = all(it[0] == "P" for it in items) and not terminal
        spec = "" if plain else spec_string(items, terminal)
        manifest_hooks.append((name, addr, idx, stolen, spec))
        notes.append("hook %-24s @0x%x  slot %d  bytes sobrescritos: %d (%s)%s%s" % (
            name, addr, idx, stolen_n, stolen.hex(), "  [relocacao: %s]" % spec if spec else "",
            "" if size is not None else "  [AVISO: tamanho da funcao desconhecido; checagens de seguranca reduzidas]"))

    # 4) saidas
    os.makedirs(os.path.dirname(os.path.abspath(a.out_exe)), exist_ok=True)
    with open(a.out_exe, "wb") as fh:
        fh.write(data)
    os.chmod(a.out_exe, 0o755)
    with open(a.manifest, "w") as fh:
        fh.write("# modkit manifest v1 (gerado por tools/patch.py)\n")
        fh.write("exe_uuid\t%s\n" % mo.uuid)
        fh.write("exe_sha256\t%s\n" % sha256_file(a.exe))
        fh.write("slot_base\t0x%x\n" % slot_base)
        fh.write("slot_count\t%d\n" % max_hooks)
        for name, addr, idx, stolen, spec in manifest_hooks:
            fh.write("hook\t%s\t0x%x\t%d\t%s%s\n" % (name, addr, idx, stolen.hex(), ("\t" + spec) if spec else ""))
    for n in notes:
        print("  " + n)
    print("copia patchada: %s (%d hooks)" % (a.out_exe, len(hooks)))


# ----------------------------------------------------------------------------- verify
def cmd_verify(a):
    """Compara a copia com o original: so podem diferir o cabecalho (novo load command) e os bytes dos hooks."""
    orig = open(a.exe, "rb").read()
    pat = open(a.patched, "rb").read()
    if len(orig) != len(pat):
        raise PatchError("tamanhos diferentes (%d vs %d)" % (len(orig), len(pat)))
    mo, mp = MachO(orig), MachO(pat)
    if mo.uuid != mp.uuid:
        raise PatchError("UUID mudou")
    man = {"hook": []}
    for line in open(a.manifest):
        p = line.rstrip("\n").split("\t")
        if line.startswith("#") or len(p) < 2:
            continue
        if p[0] == "hook":
            man["hook"].append((p[1], int(p[2], 16), int(p[3]), bytes.fromhex(p[4])))
        else:
            man[p[0]] = p[1]
    if man.get("exe_uuid") != mo.uuid:
        raise PatchError("o manifesto e de outro executavel (UUID diferente)")
    if man.get("exe_sha256") != sha256_file(a.exe):
        raise PatchError("o SHA-256 do original nao bate com o manifesto")
    allowed = [(16, 24), (mo.end_of_cmds, mp.end_of_cmds)]          # ncmds/sizeofcmds + o load command NOVO (nada mais)
    for name, addr, idx, stolen in man["hook"]:
        off = mo.vm_to_file(addr)
        allowed.append((off, off + len(stolen)))
        if bytes(orig[off:off + len(stolen)]) != stolen:
            raise PatchError("hook %s: bytes originais no manifesto nao batem com o executavel original" % name)
    n = len(orig)
    ok = [False] * n
    for lo, hi in allowed:
        for k in range(lo, min(hi, n)):
            ok[k] = True
    bad = 0
    first = None
    for k in range(n):
        if orig[k] != pat[k] and not ok[k]:
            bad += 1
            first = first if first is not None else k
    if bad:
        raise PatchError("%d bytes diferem fora das regioes esperadas (primeiro: 0x%x)" % (bad, first))
    print("verificacao OK: copia difere do original apenas no cabecalho e em %d hook(s)" % len(man["hook"]))


def cmd_check_bytes(a):
    code = bytes.fromhex(a.hex)
    if a.reloc:
        try:
            n, items, terminal = plan_window(code, 0x1000, None)
            print("OK (com relocacao), sobrescreve %d bytes: %s" % (n, spec_string(items, terminal)))
            return 0
        except PatchError as e:
            print("RECUSADO: %s" % e)
            return 1
    n, why = check_stolen(code)
    print("OK, sobrescreve %d bytes" % n if not why else "RECUSADO: " + why)
    return 0 if not why else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build")
    b.add_argument("--exe", required=True); b.add_argument("--out-exe", required=True)
    b.add_argument("--manifest", required=True); b.add_argument("--hooks", required=True)
    b.add_argument("--index", default=""); b.add_argument("--dylib-install-name", required=True)
    b.add_argument("--max-hooks", type=int, default=DEFAULT_MAX_HOOKS)
    v = sub.add_parser("verify")
    v.add_argument("--exe", required=True); v.add_argument("--patched", required=True); v.add_argument("--manifest", required=True)
    c = sub.add_parser("check-bytes"); c.add_argument("hex"); c.add_argument("--reloc", action="store_true")
    a = ap.parse_args()
    try:
        rc = {"build": cmd_build, "verify": cmd_verify, "check-bytes": cmd_check_bytes}[a.cmd](a)
    except PatchError as e:
        print("ERRO: %s" % e, file=sys.stderr)
        return 2
    return rc or 0


if __name__ == "__main__":
    sys.exit(main())
