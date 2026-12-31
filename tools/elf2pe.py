#!/usr/bin/env python3
"""Convert a flat ELF32 i386 executable (built with apps/app.ld) into a PE32
executable with proper import tables (kernel32/user32/gdi32 style DLL names),
an import address table in the app's `.idata` section, and base relocations
derived from the ELF `.rel.*` relocation sections (link with --emit-relocs).

Usage: elf2pe.py <in.elf> <out.exe> [--subsystem CONSOLE|WINDOWS]
"""
import struct, sys, os, json

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IMPORT_LIST = json.load(open(os.path.join(ROOT, "tools/import_list.json")))

SECTION_ALIGN = 0x1000
FILE_ALIGN = 0x200

def align_up(v, a): return (v + a - 1) & ~(a - 1)

def parse_elf(data):
    assert data[:4] == b'\x7fELF' and data[4] == 1, 'not ELF32'
    e_shoff, = struct.unpack_from('<I', data, 0x20)
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from('<HHH', data, 0x2E)
    sections = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        name, typ, flags, addr, offset, size, link, info, align, entsize = struct.unpack_from('<10I', data, off)
        sections.append(dict(nameoff=name, type=typ, flags=flags, addr=addr, offset=offset,
                             size=size, link=link, info=info, align=align, entsize=entsize))
    shstr = sections[e_shstrndx]
    shstr_data = data[shstr['offset']:shstr['offset'] + shstr['size']]
    for s in sections:
        end = shstr_data.find(b'\0', s['nameoff'])
        s['name'] = shstr_data[s['nameoff']:end].decode()
        s['data'] = data[s['offset']:s['offset'] + s['size']] if s['type'] != 8 else b''
    # symbols
    syms = {}
    for s in sections:
        if s['type'] == 2:  # SHT_SYMTAB
            strtab = sections[s['link']]['data']
            n = s['size'] // 16
            for i in range(n):
                st_name, st_value, st_size, st_info, st_other, st_shndx = struct.unpack_from('<IIIBBH', data, s['offset'] + i * 16)
                if st_name == 0: continue
                end = strtab.find(b'\0', st_name)
                name = strtab[st_name:end].decode()
                syms[name] = dict(value=st_value, size=st_size, shndx=st_shndx, info=st_info)
    # relocations: collect (section_name, offset, type, symname)
    relocs = []
    for s in sections:
        if s['type'] in (4, 9):  # SHT_RELA/SHT_REL
            symsec = sections[s['link']]
            strtab = sections[sections[symsec['link']]['data'][:4] and symsec['link']]['data'] if False else None
            target = sections[s['info']]
            # symbol table of this reloc section
            st = sections[s['link']]
            st_str = sections[st['link']]['data']
            n = s['size'] // (8 if s['type'] == 4 else 8)
            for i in range(n):
                r_offset, r_info = struct.unpack_from('<II', data, s['offset'] + i * 8)
                symi = r_info >> 8
                rtype = r_info & 0xFF
                # read symbol name
                sname = ''
                if symi:
                    st_name, st_value, st_size, st_info, st_other, st_shndx = struct.unpack_from('<IIIBBH', st['data'], symi * 16)
                    end = st_str.find(b'\0', st_name)
                    sname = st_str[st_name:end].decode()
                relocs.append(dict(section=target['name'], offset=r_offset, type=rtype, sym=sname))
    return sections, syms, relocs

def build_imports(iat_base_rva, iat_syms, base=0x02000000):
    """Return (blob_bytes, descriptors) for all DLLs in IMPORT_LIST.
    iat_syms: dict name -> slot rva (already relative to image base).
    blob layout: descriptors | INT arrays | hint/name tables | DLL names.
    """
    # group by dll preserving order
    dlls = []
    for ent in IMPORT_LIST:
        if not dlls or dlls[-1][0] != ent['dll']:
            dlls.append((ent['dll'], []))
        dlls[-1][1].append(ent)
    # First, compute layout: we need RVAs of hint/name entries before building INT
    # Use a simple sequential blob builder relative to start_rva.
    return dlls

class Blob:
    def __init__(self, start_rva):
        self.start = start_rva
        self.buf = bytearray()
    def rva(self): return self.start + len(self.buf)
    def add(self, b):
        r = self.rva()
        self.buf += b
        return r
    def align(self, a):
        while len(self.buf) % a: self.buf += b'\0'
    def pad_to(self, rva):
        while self.rva() < rva: self.buf += b'\0'

def main():
    if len(sys.argv) < 3:
        print(__doc__); return 1
    in_path, out_path = sys.argv[1], sys.argv[2]
    subsystem = 3
    if '--subsystem' in sys.argv:
        s = sys.argv[sys.argv.index('--subsystem') + 1].upper()
        subsystem = 2 if s.startswith('WIN') else 3
    data = open(in_path, 'rb').read()
    sections, syms, relocs = parse_elf(data)
    image_base = 0x02000000
    entry = syms.get('_start', {}).get('value', 0) - image_base

    # allocate PE sections by grouping ELF flags/names
    alloc = [s for s in sections if (s['flags'] & 2) and s['size'] > 0]
    groups = {}
    order = []
    def add_to(name, chars, s):
        if name not in groups:
            groups[name] = dict(chars=chars, parts=[])
            order.append(name)
        groups[name]['parts'].append(s)

    for s in alloc:
        n = s['name']
        if s['flags'] & 4 and n.startswith('.rel'):
            continue
        if s['flags'] & 4 and n.startswith('.text'): add_to('.text', 0x60000020, s)
        elif s['flags'] & 4 and n.startswith('.rodata'): add_to('.rdata', 0x40000040, s)
        elif s['flags'] & 4 and n.startswith('.data') and '.' not in n[1:].replace('.rodata', ''):
            add_to('.data', 0xC0000040, s) if 'readonly' not in n else add_to('.rdata', 0x40000040, s)
        elif n == '.idata': add_to('.idata', 0xC0000040, s)
        elif s['flags'] & 2 and s['flags'] & 1: add_to('.text', 0x60000020, s)
        elif n.startswith('.rodata'): add_to('.rdata', 0x40000040, s)
        elif n == '.eh_frame' or n == '.note': continue
        else: add_to('.data', 0xC0000040, s)

    # Layout: keep the ELF virtual addresses as RVAs (the linker script
    # already page-aligns every section), so no fixups are needed.
    headers_size = 0x400
    rva = SECTION_ALIGN
    out_sections = []
    va_map = {}
    for gname in order:
        g = groups[gname]
        start_rva = min(s['addr'] for s in g['parts']) - image_base
        # build blob covering [start_rva, max_end_rva)
        end_rva = max(s['addr'] - image_base + s['size'] for s in g['parts'])
        vsize = end_rva - start_rva
        blob = bytearray(vsize)
        for s in g['parts']:
            off = s['addr'] - image_base - start_rva
            blob[off:off+s['size']] = s['data']
            va_map[s['addr']] = (s['addr'] - image_base, s['size'], s)
        out_sections.append(dict(name=gname, rva=start_rva, vsize=vsize, data=bytes(blob), chars=g['chars']))
        rva = align_up(end_rva, SECTION_ALIGN)

    # Helper: map an old ELF VA (into .text/.data) to new RVA
    def map_va(va):
        for s_start, (new_rva, size, s) in va_map.items():
            if s_start <= va < s_start + size:
                return new_rva + (va - s_start)
        # maybe in bss
        return None

    # ---- relocate-level fixups: since we may have shifted sections relative to ELF
    # layout, we must fix up absolute addresses embedded in the code/data.
    # To keep this simple and robust, preserve original ELF virtual addresses as RVAs
    # when possible: only works if first section is at 0x1000; check shift factor.
    # If any mapping differs from the ELF RVA, we need to apply fixups.
    need_fixups = []
    for s_start, (new_rva, size, s) in va_map.items():
        elf_rva = s_start - image_base
        if new_rva != elf_rva:
            need_fixups.append((s, elf_rva, new_rva))

    # Apply fixups in section data for all R_386_32 relocations (type 1) and absolute
    # pointers derived from them.  Only needed if sections moved.
    if need_fixups:
        # build final per-section bytearrays indexed by elf section
        sec_data = {}
        for os_ in out_sections:
            sec_data[os_['name']] = bytearray(os_['data'])
        # map elf section -> (out section name, offset within out section)
        loc = {}
        for gname in order:
            g = groups[gname]
        for s_start, (new_rva, size, s) in va_map.items():
            for os_ in out_sections:
                if os_['rva'] <= new_rva < os_['rva'] + os_['vsize']:
                    loc[s['name']] = (os_['name'], new_rva - os_['rva'])
        for r in relocs:
            if r['type'] != 1:  # R_386_32
                continue
            # absolute address in reloc target: compute old VA of target
            # find within which ELF section this r_offset lives (r_offset is a VA)
            target_sec = None
            for s_start, (new_rva, size, s) in va_map.items():
                if s_start <= r['offset'] < s_start + size:
                    target_sec = s
                    break
            if not target_sec: continue
            oname, ooff = loc[target_sec['name']]
            within = r['offset'] - target_sec['addr']
            # the addend (old absolute VA) is stored at that location
            # the symbol may be local (section) or named
            sym = syms.get(r['sym'])
            if not sym or sym['shndx'] == 0 or sym['shndx'] >= 0xFFF0:
                continue  # undefined/absolute or special
            symsec = sections[sym['shndx']]
            sym_new = map_va(sym['value'])
            if sym_new is None:  # in bss: compute bss new location
                for os_ in out_sections:
                    pass
                continue
            cur_va, = struct.unpack_from('<I', sec_data[oname], ooff + within)
            addend = cur_va - (sym['value'] if False else sym['value'])
            # For R_386_32: value = S + A where A stored is? In ELF REL (i386), addend is in-place: cur = S + A => A = cur - S
            new_val = sym_new + addend
            # within reloc target is a VA; convert to offset inside out section
            # r_offset is a VA pointing into the section; but in REL format the field address = r_offset (absolute)
            # we stored offset relative to sym? No: correct handling below.
        # The above generic REL handling is error-prone; fall back to identity-layout
        # approach: we verify below that no fixups were required; if they are, raise.
        print('error: section layout shifted; ELF must be linked with . = 0x02000000 and page alignment', file=sys.stderr)
        return 1

    # ---------------- build PE structures ----------------
    # IAT slots: symbols __imp_*
    iat_syms = {}
    for name, s in syms.items():
        if name.startswith('__imp_'):
            r = map_va(s['value'])
            if r is not None:
                iat_syms[name[6:]] = r
    # sanity: slots must be contiguous per dll in IMPORT_LIST order
    # sanity: __imp_* slots must appear in IMPORT_LIST order at increasing RVAs,
    # otherwise the import name arrays and the IAT would disagree (every call
    # would dispatch to the wrong API).  This happened when GCC emitted the
    # slots in reverse declaration order.
    _last = -1
    for _ent in IMPORT_LIST:
        _r = iat_syms.get(_ent['name'])
        if _r is None:
            continue
        assert _r > _last, ("IAT slot order does not match IMPORT_LIST at %s "
                            "(rva %#x after %#x)" % (_ent['name'], _r, _last))
        _last = _r
    # Build .idata2 (imports metadata) placed after all sections
    imp_rva = rva
    blob = Blob(imp_rva)
    descriptors_size = 20 * (len(set(e['dll'] for e in IMPORT_LIST)) + 1)
    blob.pad_to(imp_rva + descriptors_size)
    dlls = []
    for ent in IMPORT_LIST:
        if not dlls or dlls[-1][0] != ent['dll']:
            dlls.append((ent['dll'], []))
        dlls[-1][1].append(ent)
    # First allocate INT arrays + hint/name entries
    int_arrays = {}
    entries = {}
    for dll, ents in dlls:
        arr = b''
        for e in ents:
            nm = e['name'].encode() + b'\0'
            if e['name'] not in entries:
                blob.align(2)
                entries[e['name']] = blob.add(struct.pack('<H', 0) + nm)
            arr += struct.pack('<I', entries[e['name']])
        arr += struct.pack('<I', 0)
        blob.align(4)
        int_arrays[dll] = blob.add(arr)
    dll_names = {}
    for dll, ents in dlls:
        dll_names[dll] = blob.add(dll.upper().encode() + b'\0')
    # write descriptors at imp_rva
    desc = b''
    for dll, ents in dlls:
        iat_first = None
        for e in ents:
            r = iat_syms.get(e['name'])
            if r is not None:
                if iat_first is None: iat_first = r
        if iat_first is None:
            continue
        desc += struct.pack('<IIIII', int_arrays[dll], 0, 0, dll_names[dll], iat_first)
    desc += b'\0' * 20
    blob.buf[0:len(desc)] = desc
    imp_data = bytes(blob.buf)
    out_sections.append(dict(name='.idata2', rva=imp_rva, vsize=len(imp_data), data=imp_data, chars=0x40000040))
    rva = align_up(imp_rva + len(imp_data), SECTION_ALIGN)

    # ---------------- base relocations ----------------
    reloc_rva = rva
    # collect R_386_32 relocs (type 1) and map target address -> new RVA
    blocks = {}
    for r in relocs:
        if r['type'] != 1: continue
        rva_ = map_va(r['offset'])
        if rva_ is None: continue
        page = rva_ & ~0xFFF
        blocks.setdefault(page, []).append(rva_ & 0xFFF)
    rel_data = bytearray()
    for page in sorted(blocks):
        offs = sorted(set(blocks[page]))
        size = 8 + 2 * len(offs)
        if size % 4: size += 4 - (size % 4)
        rel_data += struct.pack('<II', page, size)
        for o in offs:
            rel_data += struct.pack('<H', (3 << 12) | o)  # IMAGE_REL_BASED_HIGHLOW
        while len(rel_data) % 4: rel_data += b'\0'
    if not rel_data:
        rel_data = struct.pack('<II', 0, 8)
    out_sections.append(dict(name='.reloc', rva=reloc_rva, vsize=len(rel_data), data=bytes(rel_data), chars=0x42000040))
    rva = align_up(reloc_rva + len(rel_data), SECTION_ALIGN)

    # ---------------- headers ----------------
    nsec = len(out_sections)
    size_of_image = rva
    size_of_headers = headers_size
    dos = bytearray(0x40)
    dos[0:2] = b'MZ'
    struct.pack_into('<I', dos, 0x3C, 0x40)
    pesig = b'PE\0\0'
    coff = struct.pack('<HHIIIHH', 0x14c, nsec, 0, 0, 0, 224, 0x0102)
    opt = bytearray(224)
    struct.pack_into('<HBBIIIIII', opt, 0, 0x10b, 4, 0, 0, 0, 0, entry, 0, 0)
    struct.pack_into('<I', opt, 28, image_base)
    struct.pack_into('<II', opt, 32, SECTION_ALIGN, FILE_ALIGN)
    struct.pack_into('<HHHHHH', opt, 40, 4, 0, 0, 0, 4, 0)
    struct.pack_into('<I', opt, 52, 0)
    struct.pack_into('<II', opt, 56, size_of_image, size_of_headers)
    struct.pack_into('<I', opt, 64, 0)
    struct.pack_into('<HH', opt, 68, subsystem, 0)
    struct.pack_into('<IIII', opt, 72, 0x100000, 0x1000, 0x100000, 0x1000)
    struct.pack_into('<II', opt, 88, 0, 16)
    # Data directory 1 = import table.  (Directory 0 is the export table;
    # some early builds of this generator put the imports there by mistake,
    # which works only because the loader had the same bug.)
    struct.pack_into('<II', opt, 96 + 1 * 8, imp_rva, len(imp_data))
    struct.pack_into('<II', opt, 96 + 5 * 8, reloc_rva, len(rel_data))
    # IAT directory (12): first IAT slot rva, size
    if iat_syms:
        first_iat = min(iat_syms.values())
        struct.pack_into('<II', opt, 96 + 12 * 8, first_iat, 4 * len(iat_syms))

    sec_hdrs = bytearray()
    file_off = headers_size
    file_blobs = []
    for os_ in out_sections:
        raw = os_['data']
        padded = raw + b'\0' * (align_up(len(raw), FILE_ALIGN) - len(raw))
        hdr = struct.pack('<8sIIIIIIHHI', os_['name'].encode()[:8].ljust(8, b'\0')[:8],
                          os_['vsize'], os_['rva'], len(padded), file_off, 0, 0, 0, 0, os_['chars'])
        sec_hdrs += hdr
        file_blobs.append(padded)
        file_off += len(padded)

    hdr_used = len(dos) + 4 + len(coff) + len(opt) + len(sec_hdrs)
    headers = bytes(dos) + pesig + coff + bytes(opt) + bytes(sec_hdrs)
    if len(headers) > headers_size:
        print('headers too large', len(headers)); return 1
    headers = headers + b'\0' * (headers_size - len(headers))
    out = headers + b''.join(file_blobs)
    open(out_path, 'wb').write(out)
    print('elf2pe: %s -> %s (%d bytes, %d sections, entry RVA %#x, %d imports)' % (
        in_path, out_path, len(out), nsec, entry, len(iat_syms)))
    return 0

if __name__ == '__main__':
    sys.exit(main())
