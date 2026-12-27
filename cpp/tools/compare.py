#!/usr/bin/env python3
# Sammenligner C++- og JS-motoren på alle testtilfeller
import json, os, subprocess, sys, tempfile
D = sys.argv[1]; cli = sys.argv[2]; only = sys.argv[3] if len(sys.argv) > 3 else None
U = os.environ.get('UT') or os.path.join(tempfile.gettempdir(), 'nc-sammenlign')
U = os.path.join(U, 'svar-' + os.path.basename(os.path.normpath(D)))  # egne svar for hvert sett: filnavnene er de samme
os.makedirs(U, exist_ok=True)
bad = 0; tot = 0
def first_diff(a, b, path=''):
    if type(a) != type(b) and not (isinstance(a, (int, float)) and isinstance(b, (int, float))):
        return f'{path}: {str(a)[:200]} != {str(b)[:200]}'
    if isinstance(a, dict):
        for k in sorted(set(a) | set(b)):
            if k not in a: return f'{path}.{k} mangler i C++ ({str(b[k])[:150]})'
            if k not in b: return f'{path}.{k} finnes bare i C++ ({str(a[k])[:150]})'
            r = first_diff(a[k], b[k], path + '.' + k)
            if r: return r
        return None
    if isinstance(a, list):
        for i in range(min(len(a), len(b))):
            r = first_diff(a[i], b[i], f'{path}[{i}]')
            if r: return r
        if len(a) != len(b): return f'{path}: lengde {len(a)} != {len(b)}' + (f' ekstra C++: {str(a[len(b)])[:200]}' if len(a) > len(b) else f' ekstra JS: {str(b[len(a)])[:200]}')
        return None
    if isinstance(a, float) or isinstance(b, float):
        if abs(a - b) > 2e-3 * max(1, abs(a), abs(b)) and abs(a-b) > 2e-3: return f'{path}: {a} != {b}'
        return None
    return None if a == b else f'{path}: {str(a)[:200]} != {str(b)[:200]}'
for f in sorted(os.listdir(D)):
    if only and only not in f: continue
    tot += 1
    c = os.path.join(D, f); oc = f'{U}/{f}.cpp'; oj = f'{U}/{f}.js'
    subprocess.run([cli, c, oc], check=False)
    if not os.path.exists(oj) or os.path.getmtime(oj) < os.path.getmtime(c):
        subprocess.run(['node', os.path.join(os.path.dirname(__file__), 'js_dump.js'), c, oj], check=True)
    a = json.load(open(oc)); b = json.load(open(oj))
    r = first_diff(a, b)
    if r: bad += 1; print(f, r) if bad <= 40 else None
print(f'{tot - bad} av {tot} like')
sys.exit(1 if bad else 0)
