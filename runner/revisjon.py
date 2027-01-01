#!/usr/bin/env python3
"""Fører en versjon inn i revisjonsdokumentet.
  revisjon.py kontroll TEKST                          bare kontroll av teksten
  revisjon.py INN.docx UT.docx X.Y.Z TEKST BESTÅTT    skriver UT.docx

TEKST er docs/revisjon/X.Y.Z.md:
  linje 1        hovedinnholdet, slik det skal stå i oversikten øverst i dokumentet
  så ett avsnitt ingressen under «Versjon X.Y.Z»
  så punktene    linjer som begynner med «- ». {tester} byttes med antall tester som besto"""
import datetime, os, re, shutil, sys, zipfile
from xml.sax.saxutils import escape


def stopp(s): sys.exit('FEIL: ' + s)


def les(fil):
    if not os.path.exists(fil): stopp(f'mangler {fil}')
    L = [x.strip() for x in open(fil, encoding='utf-8') if x.strip()]
    if len(L) < 3 or any(x.startswith(('-', '#')) for x in L[:2]) or not all(x.startswith('- ') for x in L[2:]):
        stopp(f'{fil} skal ha én linje til oversikten, én linje ingress og så punkter som begynner med «- »')
    if any('{tester}' in x for x in L[:2]) or not any('{tester}' in x for x in L[2:]): stopp(f'{fil} skal ha {{tester}} i punktet om testene, og bare i punktene')
    return L[0], L[1], [x[2:] for x in L[2:]]


def avsnitt(tekst, ppr=''):
    return f'<w:p><w:pPr>{ppr}</w:pPr><w:r><w:t xml:space="preserve">{escape(tekst)}</w:t></w:r></w:p>'


def main():
    a = sys.argv[1:]
    if len(a) == 2 and a[0] == 'kontroll': les(a[1]); return
    if len(a) != 5: sys.exit(__doc__)
    inn, ut, V, tekst, tester = a
    kort, ingress, punkter = les(tekst)
    z = zipfile.ZipFile(inn)
    x = z.read('word/document.xml').decode('utf-8')
    if f'>Versjon {V}</w:t>' in x:  # helt lik kopi, så gi-ut.sh ser at ingenting er endret og lar den forrige utgaven stå
        print(f'{V} står allerede i dokumentet'); shutil.copyfile(inn, ut); return
    else:
        # øverst i tabellen: kopier den nyeste raden, så formatet blir likt
        rader = re.findall(r'<w:tr>.*?</w:tr>', x, re.S)
        if len(rader) < 2 or len(re.findall(r'<w:t[ >]', rader[1])) != 3: stopp('kjenner ikke igjen tabellen i oversikten')
        ord_ = iter((V, 'C++', kort))
        rad = re.sub(r'<w:t(?: [^>]*)?>[^<]*</w:t>', lambda m: f'<w:t xml:space="preserve">{escape(next(ord_))}</w:t>', rader[1])
        ny = x.replace(rader[1], rad + rader[1], 1)
        # sist blant versjonene: foran «Kjente begrensninger»
        slutt = ny.find('>Kjente begrensninger</w:t>')
        i = ny.rfind('<w:p>', 0, slutt)
        nr = re.findall(r'<w:pStyle w:val="ListParagraph"/><w:numPr>.*?</w:numPr>', ny[:i], re.S)
        if slutt < 0 or i < 0 or not nr: stopp('finner ikke «Kjente begrensninger» i dokumentet')
        d = avsnitt('Versjon ' + V, '<w:pStyle w:val="Heading2"/>') + avsnitt(ingress)
        d += ''.join(avsnitt(p.replace('{tester}', tester), nr[-1]) for p in punkter)
        ny = ny[:i] + d + ny[i:]
        dag = datetime.date.today()
        mnd = ('jan.', 'feb.', 'mars', 'april', 'mai', 'juni', 'juli', 'aug.', 'sep.', 'okt.', 'nov.', 'des.')[dag.month - 1]
        ny, n = re.subn(r'>\d+\. [a-z]+\.? \d{4} · ', f'>{dag.day}. {mnd} {dag.year} · ', ny, count=1)
        if not n: stopp('finner ikke datoen øverst i dokumentet')
    with zipfile.ZipFile(ut, 'w', zipfile.ZIP_DEFLATED) as o:
        for i in z.infolist(): o.writestr(i.filename, ny.encode('utf-8') if i.filename == 'word/document.xml' else z.read(i.filename))


main()
