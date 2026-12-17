#!/usr/bin/env python3
"""Put a one-page cover PDF in front of a body PDF, using only the Python standard library.

The manual used to merge its cover with pypdf. pypdf is not part of the build here, so this small
merger does the same job for the classic-xref PDFs that reportlab and wkhtmltopdf produce. It
copies every object unchanged (renumbering indirect references in the body), joins the two page
trees under a new root, and writes a fresh xref table. It does not decode or recompress streams.
"""
import re
import sys


def _xref_sections(data):
    m = re.search(rb"startxref\s+(\d+)", data[data.rfind(b"startxref"):])
    if not m:
        raise ValueError("no startxref")
    pos = int(m.group(1))
    seen = set()
    out = []
    while pos is not None and pos not in seen:
        seen.add(pos)
        if data[pos:pos + 4] != b"xref":
            raise ValueError("not a classic xref table")
        end = data.find(b"trailer", pos)
        if end < 0:
            raise ValueError("no trailer")
        block = data[pos + 4:end]
        entries = {}
        cur = 0
        for line in block.split(b"\n"):
            line = line.strip()
            if not line:
                continue
            hm = re.match(rb"^(\d+)\s+(\d+)$", line)
            if hm:
                cur = int(hm.group(1))
                continue
            em = re.match(rb"^(\d{10})\s+(\d{5})\s+([nf])", line)
            if em:
                entries[cur] = (int(em.group(1)), int(em.group(2)), em.group(3))
                cur += 1
        trailer_block = data[end:data.find(b"startxref", end)]
        tm = re.search(rb"/Prev\s+(\d+)", trailer_block)
        out.append((entries, trailer_block))
        pos = int(tm.group(1)) if tm else None
    return out


def _parse(data):
    sections = _xref_sections(data)
    entries = {}
    trailer = {}
    for sec_entries, sec_trailer in reversed(sections):
        for k, v in sec_entries.items():
            if k not in entries:
                entries[k] = v
        for key in (b"Root", b"Info"):
            m = re.search(rb"/" + key + rb"\s+(\d+)\s+(\d+)\s+R", sec_trailer)
            if m and key not in trailer:
                trailer[key] = (int(m.group(1)), int(m.group(2)))
    objects = {}
    for num, (off, gen, kind) in entries.items():
        if kind != b"n" or off == 0:
            continue
        m = re.match(rb"\s*(\d+)\s+(\d+)\s+obj\b", data[off:off + 64])
        if not m:
            raise ValueError(f"object {num}: bad header at {off}")
        body_start = off + m.end()
        endobj = data.find(b"endobj", body_start)
        if endobj < 0:
            raise ValueError(f"object {num}: no endobj")
        objects[num] = data[body_start:endobj].strip(b"\r\n")
    return objects, trailer


def _rewrite_refs(body, shift):
    if not shift:
        return body
    sm = re.search(rb"(?<![A-Za-z])stream\r?\n", body)
    if sm:
        prefix, middle, suffix = body[:sm.start()], body[sm.start():], b""
        em = re.search(rb"endstream", middle)
        if em:
            suffix = middle[em.end():]
            middle = middle[:em.end()]
    else:
        prefix, middle, suffix = body, b"", b""
    pat = re.compile(rb"(?<![A-Za-z0-9_])(\d+)\s+(\d+)\s+R(?![A-Za-z0-9_])")

    def sub(m):
        return b"%d %s R" % (int(m.group(1)) + shift, m.group(2))

    return pat.sub(sub, prefix) + middle + pat.sub(sub, suffix)


def _obj_text(objects, num):
    if num not in objects:
        raise ValueError(f"missing object {num}")
    return objects[num]


def _ref_from_dict(text, key):
    m = re.search(rb"/" + key + rb"\s+(\d+)\s+(\d+)\s+R", text)
    if not m:
        raise ValueError(f"no /{key.decode()} reference")
    return int(m.group(1))


def merge(cover_path, body_path, out_path):
    cover_data = open(cover_path, "rb").read()
    body_data = open(body_path, "rb").read()
    cover, cover_trailer = _parse(cover_data)
    body, body_trailer = _parse(body_data)
    if b"Root" not in cover_trailer or b"Root" not in body_trailer:
        raise ValueError("PDF trailer has no /Root")

    cover_root = cover_trailer[b"Root"][0]
    body_root = body_trailer[b"Root"][0]
    cover_pages = _ref_from_dict(_obj_text(cover, cover_root), b"Pages")
    body_pages = _ref_from_dict(_obj_text(body, body_root), b"Pages")
    cm = re.search(rb"/Count\s+(\d+)", _obj_text(cover, cover_pages))
    bm = re.search(rb"/Count\s+(\d+)", _obj_text(body, body_pages))
    if not cm or not bm:
        raise ValueError("page tree has no /Count")
    total_pages = int(cm.group(1)) + int(bm.group(1))

    cover_max = max(cover)
    body_max = max(body)
    shift = cover_max

    merged = dict(cover)
    for num, raw in body.items():
        merged[num + shift] = _rewrite_refs(raw, shift)

    new_pages = cover_max + body_max + 1
    new_root = new_pages + 1
    merged[new_pages] = (b"<< /Type /Pages /Kids [%d 0 R %d 0 R] /Count %d >>"
                         % (cover_pages, body_pages + shift, total_pages))
    merged[new_root] = b"<< /Type /Catalog /Pages %d 0 R >>" % new_pages

    out = bytearray(b"%PDF-1.4\n%\xe2\xe3\xcf\xd3\n")
    offsets = {}
    for num in sorted(merged):
        offsets[num] = len(out)
        out += b"%d 0 obj\n" % num
        out += merged[num]
        out += b"\nendobj\n"
    xref_off = len(out)
    size = max(merged) + 1
    out += b"xref\n0 %d\n" % size
    out += b"0000000000 65535 f \n"
    for num in range(1, size):
        if num in offsets:
            out += b"%010d 00000 n \n" % offsets[num]
        else:
            out += b"0000000000 00000 f \n"
    trailer = b"<< /Size %d /Root %d 0 R" % (size, new_root)
    if b"Info" in body_trailer:
        info_num = body_trailer[b"Info"][0]
        if info_num in body:
            trailer += b" /Info %d 0 R" % (info_num + shift)
    out += b"trailer\n" + trailer + b" >>\nstartxref\n%d\n%%%%EOF\n" % xref_off
    with open(out_path, "wb") as f:
        f.write(out)
    return total_pages


def main():
    if len(sys.argv) != 4:
        print("usage: pdf_cover_merge.py COVER.pdf BODY.pdf OUT.pdf", file=sys.stderr)
        return 2
    try:
        pages = merge(sys.argv[1], sys.argv[2], sys.argv[3])
    except Exception as exc:
        print(f"merge failed: {exc}", file=sys.stderr)
        return 1
    print(f"merged {sys.argv[3]} ({pages} pages)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
