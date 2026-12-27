#!/usr/bin/env python3
# Ødelegg eksemplene tilfeldig: lag_fuzz.py EKSEMPLER UT ANTALL
import glob, os, random, sys
random.seed(5)
src = sorted(glob.glob(sys.argv[1] + '/*')); ut = sys.argv[2]; os.makedirs(ut, exist_ok=True)
EKSTRA = ['G2 X10 Z-5 R3', 'G76 X20. Z-30. P1200 Q300 F1.5', 'G68.2 X0Y0Z0I0J45K0', 'G43.4 H1', 'G41 D1 X5', 'G83 Z-20 R2 Q1 F.1', 'G84 Z-15 R3 F1.', 'G1 X0 Y0 Z-100', 'G0 X-300 Z-300', 'M200', 'B45.', 'G12.1', 'G7.1 C40.', 'G92 X30. Z-20. F2.', 'C720.']
for i in range(int(sys.argv[3])):
    L = open(random.choice(src), errors='replace').read().splitlines()
    for _ in range(random.randint(3, 25)):
        k = random.randrange(len(L)); r = random.random()
        if r < .3: L[k] = L[k].replace(random.choice('XYZRFCB0123456789'), random.choice(['-', '.', '9', '0', '']), 1)
        elif r < .5: L.insert(k, random.choice(EKSTRA))
        elif r < .7 and len(L) > 5: del L[k]
        elif r < .85: q = random.randrange(len(L)); L[k], L[q] = L[q], L[k]
        else: L.insert(k, L[random.randrange(len(L))])
    open(f'{ut}/f{i:02d}.nc', 'w').write('\n'.join(L))
