"""Repeat the frozen vector and motion checks with native C++ binaries."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import subprocess
import sys


def compare(index):
    entry = cases[index]
    try:
        assert entry['url'].startswith(('https://raw.githubusercontent.com/', 'https://sembiance.com/'))
        data = subprocess.check_output(
            ['curl', '--proto', '=https', '--max-time', '60', '--max-filesize', str(entry['bytes']),
             '--retry', '2', '-fsSL', entry['url']])
        assert len(data) == entry['bytes']
        assert hashlib.sha256(data).hexdigest() == entry['sha256']

        def probe(name, *args, payload=data):
            result = subprocess.run([Path('build', name), *args], input=payload, timeout=1200,
                                    capture_output=True)
            output = result.stdout.decode().split()
            if result.returncode == 1 and 'rejection' in entry:
                return ['failed', result.stderr.decode()[:80], output]
            result.check_returncode()
            return output

        if 'hash131' in entry:
            output = probe('stage42_replay', '--compare-memory')
            assert output[0] == entry['dimensions'] and output[1::3] == entry['hash131']
        else:
            output = probe('stage51_replay')
            if 'rejection' in entry:
                assert output == entry['rejection']
            else:
                assert 'x'.join(output[:2]) == entry['dimensions']
                if index == 405:
                    # W3C aria-list.svg. Check the old pixels without the
                    # attribute rules, then spell out the styling directly.
                    assert entry['sha256'] == '47ed0426a11d44b586eb83568daccdaa730ea2f48a7dc3f273679c8fd9fb385d'
                    plain = data[:data.index(b'    [role="heading"]')] + data[data.index(b'  </style>'):]
                    before = probe('stage51_replay', payload=plain)
                    assert before[:2] == output[:2] and list(map(int, before[2:])) == entry['crc32']
                    inline = plain.replace(b'<text role="heading"',
                                           b'<text style="font-size:40px;font-weight:bold;fill:green"')
                    inline = inline.replace(b'id="fruit"', b'id="fruit" stroke-width="3px"')
                    assert output == probe('stage51_replay', payload=inline)
                    assert list(map(int, output[2:])) == [2521773263, 3675320354, 3219784020,
                                                        2903844669, 2120199623, 2120199623]
                elif index == 111:
                    # Preserve the original reference. Reproduce it using
                    # the legacy shared clock, then check each independent
                    # component against separately baked integer samples.
                    from stage70_tween import samples
                    old = probe('stage51_replay', payload=samples(data, False))
                    assert old[:2] == output[:2] and list(map(int, old[2:])) == entry['crc32']
                    assert output == probe('stage51_replay', payload=samples(data, True))
                    assert list(map(int, output[2:])) == [2482892820, 2344404829, 3783691838,
                                                         2859592462, 3694581994, 3991217083]
                else:
                    assert list(map(int, output[2:])) == entry['crc32']
        if 'playback' in entry:
            expected = entry['playback']
            output = (probe('stage51_smil') if expected[0] == 'bounded'
                      else probe('stage51_replay', '--cycle'))
            if output[0] in ('bounded', 'cycle'):
                # Wall time varies by host. Compare all deterministic fields.
                output[3] = expected[3]
            assert output == expected
        print(index, entry['format'], 'OK', flush=True)
    except Exception as error:
        print(index, entry['format'], 'ERR', str(error)[:160], flush=True)


if __name__ == '__main__':
    cases = list(map(json.loads, Path('docs/stage51-vectors.jsonl').read_text().splitlines()))
    # Keep the historical rejection manifest intact. Each newly supported
    # input has a pinned viewer result and all five thumbnail fingerprints.
    updates = json.loads(Path('docs/stage63-vector-changes.json').read_text())
    for index, expected in updates.items():
        original = cases[int(index)]
        assert original['sha256'] == expected['sha256'] and 'rejection' in original
        assert len(expected['hash131']) == 6
        del original['rejection']
        original.update(expected)
    part = int(sys.argv[1])
    assert 0 <= part < 4 and len(cases) == 1443
    order = sorted(range(len(cases)), key=lambda i: -cases[i]['bytes'])
    with ThreadPoolExecutor(3) as pool:
        list(pool.map(compare, order[part::4]))
