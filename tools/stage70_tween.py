"""Independent numeric check for the retained Fireworks Lottie timeline."""
from copy import deepcopy
import hashlib
import json
import math


def samples(payload, split):
    """Bake integer positions as holds so the native reader never sees easing on these properties."""
    assert hashlib.sha256(payload).hexdigest() == 'cc2eac1e9151fef5b59ef70de600b45f04b5d94f8fb7903a9e93cdd270ed566b'
    scene = json.loads(payload)
    assert all(x['sr'] == 1 and int(x['st']) == x['st'] for x in scene['layers'])

    def ease(t, key, axis):
        if t <= 0 or t >= 1:
            return min(max(t, 0), 1)
        c = axis if split else 0
        a, b = key['o']['x'][c], key['i']['x'][c]
        assert key['o']['y'][c] == 0 and key['i']['y'][c] == 1
        # These four properties have monotone x and smoothstep y. Solve
        # the cubic independently with safeguarded Newton iteration.
        u = t
        lo, hi = 0., 1.
        for _ in range(56):
            val = u * (3*a + u * (3*b - 6*a + u * (1 + 3*a - 3*b)))
            if abs(val - t) < 1e-14:
                break
            if val < t:
                lo = u
            else:
                hi = u
            slope = 3 * (a + u * (2*b - 4*a + u * (1 + 3*a - 3*b)))
            guess = u - (val - t)/slope if slope else lo
            u = guess if lo < guess < hi else (lo + hi)/2
        assert abs(val - t) < 1e-12
        # Quantize only the solved parameter to CPV's 15-bit midpoint grid.
        u = (math.ceil(u*32768) - .5)/32768
        return u*u*(3 - 2*u)

    for i, layer in enumerate(scene['assets'][0]['layers']):
        shape = layer['shapes'][0]['it'][0 if i == 3 else 2]
        keys = deepcopy(shape['s']['k'])
        fixed = []
        for t in range(55):
            j = max([j for j, k in enumerate(keys[:-1]) if k['t'] <= t] or [0])
            left, right = keys[j:j+2]
            pos = (t - left['t'])/(right['t'] - left['t'])
            start, end = left['s'], right.get('s', left['e'])
            v = [p + (q-p)*ease(pos, left, axis) for axis, (p, q) in enumerate(zip(start, end))]
            fixed.append({'t': t, 's': v, 'h': 1})
        shape['s']['k'] = fixed
    return json.dumps(scene, separators=(',', ':')).encode()
