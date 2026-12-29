#!/usr/bin/env python3
"""Tekst og samlepakke til en utgivelse. Brukes av build-release.sh.
Teksten hentes fra README.md: «## Nytt i X.Y.Z» (første linje etter overskriften er ingressen) og «## Vær oppmerksom på».
  utgivelse.py MAPPE   skriver LES-MEG.md, ChipHappens-X.Y.Z-alle-filer.zip og utgivelsestekst.md i MAPPE"""
import hashlib, os, re, sys, zipfile

O = os.path.abspath(sys.argv[1])
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
V = open('VERSJON').read().strip()
R = open('README.md', encoding='utf-8').read()


def avsnitt(navn):
    m = re.search(rf'^## {re.escape(navn)}\n+(.*?)(?=^## |\Z)', R, re.M | re.S)
    if not m: sys.exit(f'README.md mangler «## {navn}»')
    return m.group(1).strip()


ny = avsnitt('Nytt i ' + V)
ingress, _, punkter = ny.partition('\n\n')
if ingress.startswith('-') or not punkter: sys.exit(f'«Nytt i {V}» må begynne med én setning som ingress, og så punktene')
P = f'ChipHappens-{V}'
filer = [f'{P}-Windows.exe', f'{P}-Linux.AppImage', f'{P}-Linux.tar.gz']


def tekst(samle):
    alt = f'- **Alt i én pakke:** `{P}-alle-filer.zip`. Inneholder filene for Windows og Linux, kildekoden og lisensen.\n' if samle else ''
    return f'''{ingress}

NC-editor og simulator for Mazak Integrex, DMG Mori NTX, Fanuc dreiebenk og Mazak QuickTurn.

## Last ned

{alt}- **Windows:** `{P}-Windows.exe`. Én fil uten installasjon. Krever 64-biters Windows og OpenGL 3.3.
- **Linux:** `{P}-Linux.AppImage`. Gjør den kjørbar med `chmod +x` og start den. Krever libfuse2, eller start den med `--appimage-extract-and-run`.
- **Linux uten AppImage:** `{P}-Linux.tar.gz`. Pakk ut og start `chiphappens`.

{avsnitt('Prøvd')}

## Nytt i {V}

{punkter}

## Vær oppmerksom på

{avsnitt('Vær oppmerksom på')}

## Lisens

GPL-3.0, se [LICENSE](https://github.com/Dandyyo/ChipHappens/blob/v{V}/LICENSE).'''


open(f'{O}/LES-MEG.md', 'w', encoding='utf-8').write(tekst(False) + '\n')
with zipfile.ZipFile(f'{O}/{P}-alle-filer.zip', 'w', zipfile.ZIP_DEFLATED) as z:
    for f in filer + [f'{P}-kildekode.zip', 'LES-MEG.md']: z.write(f'{O}/{f}', f'{P}/{f}')
    z.write('../LICENSE', f'{P}/LICENSE')
sha = ''.join(f"{hashlib.sha256(open(f'{O}/{f}', 'rb').read()).hexdigest()}  {f}\n" for f in [f'{P}-alle-filer.zip'] + filer)
open(f'{O}/utgivelsestekst.md', 'w', encoding='utf-8').write(tekst(True) + f' Kildekoden ligger nederst under «Assets».\n\n## SHA-256\n\n```\n{sha}```\n')
print(f'{O}/utgivelsestekst.md')
