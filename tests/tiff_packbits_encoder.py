"""Test-only PackBits encoder: per-row packet formation, no native codec calls."""
def encode_row(row):
    result=bytearray()
    i=0
    while i<len(row):
        j=i+1
        while j<len(row) and j-i<128 and row[j]==row[i]:
            j+=1
        if j-i>=3:
            result.extend((257-(j-i),row[i]))
            i=j
            continue
        start=i
        i+=1
        while i<len(row) and i-start<128:
            if i+2<len(row) and row[i]==row[i+1]==row[i+2]:
                break
            i+=1
        result.append(i-start-1)
        result.extend(row[start:i])
    return bytes(result)
