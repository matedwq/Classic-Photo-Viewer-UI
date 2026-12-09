"""Test-only literal LZW encoder. Clears before width changes, deliberately
independent of the production dictionary and early-change logic."""
def encode_strip(raw):
    acc=bits=0
    out=bytearray()
    def put(code):
        nonlocal acc,bits
        acc=(acc<<9)|code
        bits+=9
        while bits>=8:
            bits-=8
            out.append((acc>>bits)&255)
            acc&=(1<<bits)-1
    for i in range(0,len(raw),200):
        put(256)
        for value in raw[i:i+200]:put(value)
    put(257)
    if bits:out.append(acc<<(8-bits))
    return bytes(out)
