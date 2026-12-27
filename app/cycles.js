/* Syklusveiviser for Mazak Integrex (SmoothAi EIA). Hver syklus: linjer med adresser og forklaring per verdi.
   Felt: [id, adresse, navn, forklaring, standard, valg]. Valg: r = påkrevd, i = heltall, s = liste [[verdi, tekst]], t = tekst, k = pakkes (to sifre) inn i adressen, n = skrives uten adresse (G-kode) */
(() => {
const MM = 'mm', DIA = 'diameter, mm', F = ['f', 'F', 'Mating', 'mm/omdr. i G95, mm/min i G94.', '', { r: 1 }];
const RET = ['ret', 'G', 'Retur etter hvert hull', 'G98 går tilbake til startnivået, G99 til R-nivået.', 'G99', { s: [['G98', 'G98 startnivå'], ['G99', 'G99 R-nivå']], n: 1 }];
const L = ['l', 'L', 'Antall gjentakelser', 'Tomt gir 1. L0 lagrer bare dataene (brukes før hullmønster).', '', { i: 1 }];
const mill = (g, name, desc, extra = []) => ({ g, grp: 'Borsykluser (fres)', name, desc, lines: [[RET, ['g', 'G', '', '', g, { fix: 1, n: 1 }], ['x', 'X', 'X hullposisjon', MM, '0'], ['y', 'Y', 'Y hullposisjon', MM, '0'], ['z', 'Z', 'Z bunn av hullet', 'Absolutt bunn, eller avstand fra R-nivå i G91.', '', { r: 1 }], ['r', 'R', 'R-nivå', 'Hvor ilgang stopper og mating starter.', '2.', { r: 1 }], ...extra, F, L]], after: 'G80' });
const turn = (g, name, desc, f0, f1) => ({ g, grp: 'Dreiesykluser', name, desc, lines: [f0, f1].filter(Boolean) });
const pq = [['p', 'P', 'Første N-nummer i konturen', 'Blokken der konturen starter (N10 → 10).', '10', { r: 1, i: 1 }], ['q', 'Q', 'Siste N-nummer i konturen', '', '20', { r: 1, i: 1 }]];
const hole = (g, name, desc, axis) => [['x0', axis === 'Z' ? 'X' : 'Z', axis === 'Z' ? 'X hullposisjon' : 'Z hullposisjon', axis === 'Z' ? 'Avstand fra senter (diameter i G10.9 X1).' : MM, '0'], ['c', 'C', 'C-vinkel', 'grader', '0'], ['b', axis, axis === 'Z' ? 'Z bunn av hullet' : 'X bunn av hullet', axis === 'Z' ? MM : DIA, '', { r: 1 }], ['r', 'R', 'R-nivå', 'Avstand fra startpunktet, med fortegn.', '', { r: 1 }]];
const C = [
turn('G271', 'Grovdreiing langs Z', 'Dreier bort material i flere kutt langs Z fram til konturen mellom N-numrene P og Q. Konturen skrives rett etter syklusen. Kjør G270 etterpå for finkutt.',
  [['u0', 'U', 'Kuttdybde', 'Per kutt, i radius.', '2.', { r: 1 }], ['e', 'R', 'Retrett', 'Hvor langt verktøyet løftes etter hvert kutt.', '0.5']],
  [...pq, ['u', 'U', 'Tillegg i X', 'Material igjen til finkutt, i diameter.', '0.4'], ['w', 'W', 'Tillegg i Z', 'Material igjen til finkutt.', '0.1'], F]),
turn('G272', 'Grovplaning langs X', 'Som G271, men kuttene går på tvers (langs X). Brukes på korte, store diametre.',
  [['w0', 'W', 'Kuttdybde', 'Per kutt, i Z.', '2.', { r: 1 }], ['e', 'R', 'Retrett', '', '0.5']],
  [...pq, ['u', 'U', 'Tillegg i X', 'I diameter.', '0.4'], ['w', 'W', 'Tillegg i Z', '', '0.1'], F]),
turn('G273', 'Konturgjentakelse', 'Kjører konturen flere ganger, flyttet litt nærmere for hver gang. For smidde og støpte emner som allerede har formen.',
  [['i', 'U', 'Avstand i X', 'Total material å fjerne i X, radius.', '5.', { r: 1 }], ['k', 'W', 'Avstand i Z', '', '2.', { r: 1 }], ['d', 'R', 'Antall kutt', '', '3', { r: 1, i: 1 }]],
  [...pq, ['u', 'U', 'Tillegg i X', 'I diameter.', '0.4'], ['w', 'W', 'Tillegg i Z', '', '0.1'], F]),
turn('G270', 'Finsyklus', 'Kjører konturen mellom P og Q én gang med matingen og turtallet i konturen.', pq),
turn('G274', 'Stikk og spor langs Z', 'Borer eller stikker langs Z i trinn, med retrett for sponbryting. Med X flyttes det sideveis mellom hvert spor.',
  [['e', 'R', 'Retrett', 'Tilbaketrekk mellom stikk.', '0.5']],
  [['x', 'X', 'X sluttposisjon', DIA, ''], ['z', 'Z', 'Z bunn', MM, '', { r: 1 }], ['p', 'P', 'Steg i X', 'Mellom sporene.', ''], ['qq', 'Q', 'Stikk i Z', 'Dybde per stikk.', '5.', { r: 1 }], F]),
turn('G275', 'Stikk og spor langs X', 'Stikker inn langs X i trinn. Med Z flyttes det sideveis mellom hvert stikk, for brede spor.',
  [['e', 'R', 'Retrett', '', '0.5']],
  [['x', 'X', 'X bunn av sporet', DIA, '', { r: 1 }], ['z', 'Z', 'Z sluttposisjon', 'For brede spor.', ''], ['p', 'P', 'Stikk i X', 'Dybde per stikk, radius.', '2.', { r: 1 }], ['qq', 'Q', 'Steg i Z', 'Sideflytting mellom stikk.', ''], F]),
turn('G276', 'Gjengesyklus', 'Skjærer gjenger i mange kutt med avtakende dybde. Start like utenfor gjengen.',
  [['m', 'P', 'Antall finkutt', 'Fra 1 til 99.', '1', { r: 1, i: 1, k: 1 }], ['ro', 'P', 'Gjengeutløp', 'I tideler av stigningen, 00–99.', '0', { r: 1, i: 1, k: 1 }], ['a', 'P', 'Gjengevinkel', '80, 60, 55, 30, 29 eller 0 grader.', '60', { r: 1, i: 1, k: 1 }], ['dm', 'R', 'Finkutt', 'Dybde på siste kutt, mm.', '0.04']],
  [['x', 'X', 'Kjernediameter', 'Diameter i bunnen av gjengen.', '', { r: 1 }], ['z', 'Z', 'Gjengelengde, slutt', MM, '', { r: 1 }], ['ri', 'R', 'Konisitet', 'Forskjell i radius. Tomt for rett gjenge.', ''], ['h', 'P', 'Gjengehøyde', 'Radius, mm.', '', { r: 1 }], ['d1', 'Q', 'Første kutt', 'Dybde, mm.', '', { r: 1 }], ['f', 'F', 'Stigning', MM, '', { r: 1 }]]),
turn('G290', 'Enkel dreiesyklus', 'Ett kutt langs Z: inn, langs, ut og tilbake. Gjenta med nye X-verdier på linjene under.',
  [['x', 'X', 'Diameter', DIA, '', { r: 1 }], ['z', 'Z', 'Lengde, slutt', MM, '', { r: 1 }], ['ri', 'R', 'Konisitet', 'Forskjell i radius. Tomt for rett.', ''], F]),
turn('G292', 'Enkel gjengesyklus', 'Ett gjengekutt per linje. Gjenta med mindre X til full dybde.',
  [['x', 'X', 'Diameter dette kuttet', DIA, '', { r: 1 }], ['z', 'Z', 'Gjengelengde, slutt', MM, '', { r: 1 }], ['ri', 'R', 'Konisitet', '', ''], ['f', 'F', 'Stigning', MM, '', { r: 1 }]]),
turn('G294', 'Enkel planesyklus', 'Ett kutt langs X i enden av emnet.',
  [['x', 'X', 'Diameter, slutt', DIA, '0', { r: 1 }], ['z', 'Z', 'Z dette kuttet', MM, '', { r: 1 }], ['ri', 'R', 'Konisitet', '', ''], F]),
{ g: 'G283', grp: 'Borsykluser (dreiesyklus)', name: 'Dypboring i ende', desc: 'Borer i enden langs Z med roterende verktøy, posisjonert med C. Med Q borer den i stikk.', lines: [[RET, ['g', 'G', '', '', 'G283', { fix: 1, n: 1 }], ...hole('G283', '', '', 'Z'), ['qq', 'Q', 'Stikk', 'Dybde per stikk. Tomt borer i ett drag.', ''], ['p', 'P', 'Pause i bunnen', 'Millisekunder.', '', { i: 1 }], F]], after: 'G80' },
{ g: 'G287', grp: 'Borsykluser (dreiesyklus)', name: 'Dypboring i mantel', desc: 'Borer inn fra siden langs X, posisjonert med Z og C.', lines: [[RET, ['g', 'G', '', '', 'G287', { fix: 1, n: 1 }], ...hole('G287', '', '', 'X'), ['qq', 'Q', 'Stikk', '', ''], ['p', 'P', 'Pause i bunnen', 'Millisekunder.', '', { i: 1 }], F]], after: 'G80' },
{ g: 'G284', grp: 'Borsykluser (dreiesyklus)', name: 'Gjenging i ende', desc: 'Gjenger med flytende gjengetapp. F er stigning i G95.', lines: [[RET, ['g', 'G', '', '', 'G284', { fix: 1, n: 1 }], ...hole('', '', '', 'Z'), ['p', 'P', 'Pause i bunnen', 'Millisekunder.', '', { i: 1 }], ['f', 'F', 'Stigning', 'mm/omdr. (G95).', '', { r: 1 }]]], after: 'G80' },
{ g: 'G288', grp: 'Borsykluser (dreiesyklus)', name: 'Gjenging i mantel', desc: '', lines: [[RET, ['g', 'G', '', '', 'G288', { fix: 1, n: 1 }], ...hole('', '', '', 'X'), ['p', 'P', 'Pause i bunnen', 'Millisekunder.', '', { i: 1 }], ['f', 'F', 'Stigning', '', '', { r: 1 }]]], after: 'G80' },
{ g: 'G284.2', grp: 'Borsykluser (dreiesyklus)', name: 'Synkron gjenging i ende', desc: 'Stiv gjenging. Spindel og mating er låst sammen.', lines: [[RET, ['g', 'G', '', '', 'G284.2', { fix: 1, n: 1 }], ...hole('', '', '', 'Z'), ['f', 'F', 'Stigning', '', '', { r: 1 }], ['s', 'S', 'Turtall', 'o/min', '', { i: 1 }]]], after: 'G80' },
{ g: 'G285', grp: 'Borsykluser (dreiesyklus)', name: 'Utboring i ende', desc: 'Mater inn og ut.', lines: [[RET, ['g', 'G', '', '', 'G285', { fix: 1, n: 1 }], ...hole('', '', '', 'Z'), ['p', 'P', 'Pause i bunnen', 'Millisekunder.', '', { i: 1 }], F]], after: 'G80' },
mill('G81', 'Senterboring', 'Mater ned til Z og går i ilgang opp.'),
mill('G82', 'Boring med pause', 'Som G81 med pause i bunnen for plan bunn.', [['p', 'P', 'Pause', 'Millisekunder.', '500', { i: 1 }]]),
mill('G83', 'Dypboring', 'Borer i stikk og går helt opp til R mellom hvert stikk.', [['qq', 'Q', 'Stikk', 'Dybde per stikk.', '5.', { r: 1 }]]),
mill('G73', 'Rask dypboring', 'Borer i stikk med kort retrett for sponbryting.', [['qq', 'Q', 'Stikk', '', '3.', { r: 1 }]]),
mill('G84', 'Gjenging', 'Høyregjenge. F er stigning × turtall i G94.', [['p', 'P', 'Pause', 'Millisekunder.', '', { i: 1 }]]),
mill('G74', 'Venstregjenging', '', [['p', 'P', 'Pause', 'Millisekunder.', '', { i: 1 }]]),
mill('G84.2', 'Synkron gjenging', 'Stiv gjenging.', [['s', 'S', 'Turtall', 'o/min', '', { i: 1 }]]),
mill('G85', 'Rømming', 'Mater ned og mater opp.'),
mill('G76', 'Finboring', 'Orientert spindelstopp og sideflytting før retur, så overflaten ikke ripes.', [['qq', 'Q', 'Sideflytting', MM, '0.1']]),
mill('G87', 'Bakboring', ''), mill('G89', 'Utboring med pause', '', [['p', 'P', 'Pause', 'Millisekunder.', '200', { i: 1 }]]),
{ g: 'G34.1', grp: 'Hullmønster', name: 'Hull på sirkel', desc: 'Borer like mange hull fordelt på en sirkel. Gis mens en borsyklus er aktiv, gjerne lagret med L0.', lines: [[['x', 'X', 'Senter X', MM, '0'], ['y', 'Y', 'Senter Y', MM, '0'], ['i', 'I', 'Radius', MM, '', { r: 1 }], ['j', 'J', 'Vinkel første hull', 'Grader, mot klokken fra X.', '0'], ['k', 'K', 'Antall hull', 'Minus gir motsatt rekkefølge.', '', { r: 1, i: 1 }]]] },
{ g: 'G35', grp: 'Hullmønster', name: 'Hull på linje', desc: '', lines: [[['x', 'X', 'Første hull X', MM, '0'], ['y', 'Y', 'Første hull Y', MM, '0'], ['i', 'I', 'Avstand mellom hull', MM, '', { r: 1 }], ['j', 'J', 'Vinkel på linjen', 'grader', '0'], ['k', 'K', 'Antall hull', 'Medregnet det første.', '', { r: 1, i: 1 }]]] },
{ g: 'G36', grp: 'Hullmønster', name: 'Hull på bue', desc: '', lines: [[['x', 'X', 'Senter X', MM, '0'], ['y', 'Y', 'Senter Y', MM, '0'], ['i', 'I', 'Radius', MM, '', { r: 1 }], ['j', 'J', 'Vinkel første hull', 'grader', '0'], ['p', 'P', 'Vinkel mellom hull', 'grader', '', { r: 1 }], ['k', 'K', 'Antall hull', '', '', { r: 1, i: 1 }]]] },
{ g: 'G37.1', grp: 'Hullmønster', name: 'Hull i rutenett', desc: '', lines: [[['x', 'X', 'Første hull X', MM, '0'], ['y', 'Y', 'Første hull Y', MM, '0'], ['i', 'I', 'Avstand i X', MM, '', { r: 1 }], ['p', 'P', 'Antall i X', '', '', { r: 1, i: 1 }], ['j', 'J', 'Avstand i Y', MM, '', { r: 1 }], ['k', 'K', 'Antall i Y', '', '', { r: 1, i: 1 }]]] },
{ g: 'G12.1', grp: 'Spesialfunksjoner', name: 'Polarinterpolasjon', desc: 'Fresing i enden med X og C som om de var X og Y. Brukes til sekskanter, flater og spor i ende. Konturen programmeres mellom G12.1 og G13.1.', lines: [], body: '(KONTUR: G1 X.. C.. F..)', after: 'G13.1' },
{ g: 'G07.1', grp: 'Spesialfunksjoner', name: 'Sylinderinterpolasjon', desc: 'Fresing av spor på en sylinder i et utbrettet plan: Z langs aksen og C som lengde rundt. Radius gjelder bunnen av sporet. Må stå alene i blokken.', lines: [[['ax', '', 'Rotasjonsakse', 'C for spindel 1, U for spindel 2.', 'C', { s: [['C', 'C (spindel 1)'], ['U', 'U (spindel 2)']], n: 1 }], ['rr', '', 'Radius', 'Radius i bunnen av sporet.', '', { r: 1, glue: 'ax' }]]], body: '(KONTUR: G1 Z.. C.. F..)', after: ax => 'G07.1 ' + ax + '0' },
{ g: 'G68.2', grp: 'Spesialfunksjoner', name: 'Dreid arbeidsplan', desc: 'Lager et nytt nullpunkt på en skrå flate. Vinklene er Euler-vinkler: først I om Z, så J om den nye X, så K om den nye Z. G53.1 stiller inn B og C vinkelrett på flaten. Avslutt med G69.', lines: [[['x', 'X', 'Nullpunkt X', MM, '0'], ['y', 'Y', 'Nullpunkt Y', MM, '0'], ['z', 'Z', 'Nullpunkt Z', MM, '0'], ['i', 'I', 'Vinkel 1 (om Z)', 'grader', '0'], ['j', 'J', 'Vinkel 2 (helning)', 'grader', '', { r: 1 }], ['k', 'K', 'Vinkel 3 (om ny Z)', 'grader', '0']]], body: 'G53.1\n(BEARBEIDING I DET DREIDE PLANET)', after: 'G69' },
{ g: 'G68', grp: 'Spesialfunksjoner', name: '3D-koordinatomregning', desc: 'Dreier koordinatsystemet R grader om én akse gjennom X Y Z. Velg aksen med I, J eller K. Verdiene er radius. To G68 etter hverandre legges sammen.', lines: [[['x', 'X', 'Punkt X', MM, '0'], ['y', 'Y', 'Punkt Y', MM, '0'], ['z', 'Z', 'Punkt Z', MM, '0'], ['ax', '', 'Akse', '', 'I0 J1 K0', { s: [['I1 J0 K0', 'Om X (I)'], ['I0 J1 K0', 'Om Y (J)'], ['I0 J0 K1', 'Om Z (K)']], n: 1 }], ['r', 'R', 'Vinkel', 'grader', '', { r: 1 }]]], after: 'G69' },
{ g: 'G43.4', grp: 'Spesialfunksjoner', name: 'Verktøyspisskontroll (TCP)', desc: 'Spissen på verktøyet følger den programmerte banen mens B og C beveger seg. Avsluttes med G49.', lines: [[['h', 'H', 'Korreksjonsnummer', 'H#3020 bruker verktøyet i spindelen.', '#3020', { r: 1, t: 1 }]]], body: '(5-AKSE BANE)', after: 'G49' },
{ g: 'G12', grp: 'Spesialfunksjoner', name: 'Sirkelfresing', desc: 'Freser en hel sirkel fra sentrum og tilbake. G12 med klokken, G13 mot klokken.', lines: [[['gg', 'G', 'Retning', '', 'G12', { s: [['G12', 'G12 med klokken'], ['G13', 'G13 mot klokken']], n: 1 }], ['i', 'I', 'Radius', 'Radius på sirkelen.', '', { r: 1 }], ['d', 'D', 'Korreksjonsnummer', 'For fresradius.', '', { i: 1 }], F]] },
{ g: 'G01.1', grp: 'Spesialfunksjoner', name: 'Gjenging med C-akse', desc: 'Gjenger ved å dreie C-aksen i stedet for spindelen.', lines: [[['z', 'Z', 'Z slutt', MM, '', { r: 1 }], ['x', 'X', 'X slutt', MM, ''], ['f', 'F', 'Stigning', MM, '', { r: 1 }], ['s', 'S', 'Turtall C-akse', 'o/min', '', { r: 1, i: 1 }]]] },
{ g: 'G34', grp: 'Spesialfunksjoner', name: 'Gjenge med varierende stigning', desc: 'Stigningen øker eller minker med K for hver omdreining.', lines: [[['x', 'X', 'X slutt', DIA, ''], ['z', 'Z', 'Z slutt', MM, '', { r: 1 }], ['f', 'F', 'Startstigning', MM, '', { r: 1 }], ['k', 'K', 'Endring per omdreining', 'mm, med fortegn.', '', { r: 1 }]]] },
{ g: 'G130', grp: 'Spesialfunksjoner', name: 'Tornado-gjenging', desc: 'Freser gjengehull i ett drag med spesialverktøy, med fas. Krever Y-akse og G10.9 X0. Hullposisjonen gis på linjen under, og G67 avslutter. Opsjon.', lines: [[['pl', 'G', 'Plan', '', 'G17', { s: [['G17', 'G17 hull i ende'], ['G19', 'G19 hull i mantel']], n: 1 }]], [['r', 'R', 'R-punkt', MM, '', { r: 1 }], ['z', 'Z', 'Bunn av hullet', MM, '', { r: 1 }], ['d', 'D', 'Hulldiameter', MM, '', { r: 1 }], ['t', 'T', 'Verktøydiameter', 'Mellom D/2 og D.', '', { r: 1 }], ['v', 'V', 'Hulldybde', MM, ''], ['f', 'F', 'Mating', '', '', { r: 1 }], ['h', 'H', 'Fas', 'Fast 45°.', ''], ['i', 'I', 'Stigning 1', MM, ''], ['j', 'J', 'Stigning 2', MM, ''], ['k', 'K', 'Finkutt i bunnen', '', '1', { s: [['1', 'Ja'], ['0', 'Nei']], i: 1 }], ['qq', 'Q', 'Retning', '', '0', { s: [['0', 'Med klokken'], ['1', 'Mot klokken']], i: 1 }], ['e', 'E', 'Andre R-punkt', MM, ''], ['m', 'M', 'Hullakse', '', '1', { s: [['1', 'Z eller skrå'], ['0', 'X']], i: 1 }]], [['hx', 'X', 'Hullposisjon X (eller Z)', MM, '0'], ['hy', 'Y', 'Hullposisjon Y', MM, '0']]], after: 'G67' },
{ g: 'G140', grp: 'Spesialfunksjoner', name: 'Gravering', desc: 'Graverer tekst på flaten. Med I og J legges teksten på en bue. Tomme felt bruker verdiene i parameterne. Opsjon.', lines: [[['x', 'X', 'Start X', 'Tomt: nåværende posisjon.', ''], ['y', 'Y', 'Start Y', '', ''], ['z', 'Z', 'Start Z', '', ''], ['i', 'I', 'Buesentrum, vannrett', 'Fra startpunktet. Bare for tekst på bue.', ''], ['j', 'J', 'Buesentrum, loddrett', '', ''], ['k', 'K', 'Vinkel på teksten', 'grader', ''], ['p', 'P', 'Plassering', 'Hvor teksten står i forhold til startpunktet.', '0', { s: [['0', '0'], ['1', '1'], ['2', '2']], i: 1 }], ['qq', 'Q', 'Retning på bue', '', '', { s: [['', 'Ikke bue'], ['0', '0'], ['1', '1']], i: 1 }], ['d', 'D', 'Dybde', MM, ''], ['h', 'H', 'Teksthøyde', 'Bredden blir halve høyden.', ''], ['e', 'E', 'Mating langs verktøyaksen', '% av F.', '', { i: 1 }], ['r', 'R', 'Løftehøyde', MM, ''], ['l', 'L', 'Avstand mellom tegn', MM, ''], ['txt', '', 'Tekst', 'Store bokstaver og tall.', '', { r: 1, t: 1, br: 1 }], F]] },
{ g: 'G51.2', grp: 'Spesialfunksjoner', name: 'Polygondreiing', desc: 'Roterende verktøy og emne går i fast forhold P:Q, for flater som sekskant uten C-akse. G50.2 avslutter. Opsjon.', lines: [[['p', 'P', 'Emnets turtall (forhold)', '', '1', { r: 1, i: 1 }], ['qq', 'Q', 'Verktøyets turtall (forhold)', 'Minus gir motsatt retning.', '2', { r: 1, i: 1 }], ['d', 'D', 'Spindel', '1–4 etter maskinparameter.', '1', { i: 1 }]]], body: '(BEARBEIDING)', after: 'G50.2' },
{ g: 'G08.5', grp: 'Spesialfunksjoner', name: 'Svingende kutt', desc: 'Verktøyet svinger fram og tilbake mens det dreier, så sponet brytes. G08.5 P0 avslutter. Opsjon.', lines: [[['p', 'P', '', '', '2', { fix: 1 }], ['ox', '', 'Svingeakse', 'Akse som svinger alene på koniske og runde partier. Tomt gir ingen svingning der.', '', { s: [['', 'Ingen'], ['X0', 'X'], ['Z0', 'Z']], n: 1 }], ['i', 'I', 'Svingninger per omdreining', '0,10–31,50. Tomt: automatisk.', ''], ['k', 'K', 'Utslag / mating', 'Forhold mellom svingeutslag og mating.', '']]], body: '(DREIING)', after: 'G08.5 P0' },
{ g: 'G148', grp: 'Spesialfunksjoner', name: 'Banefresing (orbit)', desc: 'Verktøyet går i en sirkelbane rundt senteret mens det freser. M763 med klokken, M764 mot klokken. G149 avslutter. Opsjon.', lines: [[['x', 'X', 'Senter X', MM, '0'], ['y', 'Y', 'Senter Y', MM, '0']], [['dir', 'M', 'Retning', '', 'M763', { s: [['M763', 'Med klokken'], ['M764', 'Mot klokken']], n: 1 }]]], body: '(BEARBEIDING)', after: 'G149' },
];
// Lag kode av verdier
const num = (v, f) => { const s = String(v).trim().replace(',', '.'); if (s === '' || f[5] && f[5].t) return s; if (/^[-+]?(\d+\.?\d*|\.\d+)$/.test(s)) { if (f[5] && f[5].i) return String(Math.round(+s)); return s.includes('.') ? s : s + '.'; } return s; };
function build(c, v) {
  const out = [], err = [];
  c.lines.forEach((ln, li) => {
    const parts = []; let pk = null;
    if (li === 0 && !ln.some(f => f[5] && f[5].fix && f[4].startsWith('G')) && !ln.some(f => f[1] === 'G' && f[5] && f[5].n)) parts.push(c.g);
    else if (li > 0 && c.g !== 'G130' && c.g !== 'G148') parts.push(c.g);
    if (c.g === 'G130' && li === 1) parts.push('G130');
    if (c.g === 'G148' && li === 0) parts.push('G148');
    for (const f of ln) {
      const o = f[5] || {}, raw = o.fix ? f[4] : v[li + f[0]] ?? '';
      if (o.r && String(raw).trim() === '') err.push(f[2]);
      if (String(raw).trim() === '') continue;
      if (o.k) { if (!pk) { pk = { a: f[1], s: '' }; parts.push(pk); } pk.s += String(Math.round(+String(raw).replace(',', '.'))).padStart(2, '0'); continue; }
      if (o.glue) { parts[parts.length - 1] += num(raw, f); continue; }
      if (o.br) { parts.push('[' + String(raw).toUpperCase().replace(/[\[\]()]/g, '') + ']'); continue; }
      parts.push(o.n ? raw : f[1] + num(raw, f));
    }
    out.push(parts.map(p => typeof p === 'object' ? p.a + p.s : p).join(' '));
  });
  if (c.body) out.push(c.body);
  if (c.after) out.push(typeof c.after === 'function' ? c.after(v['0ax'] || 'C') : c.after);
  return { code: out.join('\n'), err };
}
// Les verdier fra eksisterende kode (linjene ved markøren)
function read(c, lines) {
  const v = {};
  c.lines.forEach((ln, li) => { const t = lines[li]; if (t == null) return; const b = NC.parse(t); const used = new Set();
    for (const f of ln) { const o = f[5] || {}; if (o.fix || o.k || o.glue || o.br) continue; if (o.n) { const s = o.s && o.s.find(([x]) => x && t.toUpperCase().replace(/\s/g, '').includes(x.replace(/\s/g, ''))); if (s) v[li + f[0]] = s[0]; continue; }
      const w = b.words.find((w, i) => w.L === f[1] && !used.has(i)); if (w) { used.add(b.words.indexOf(w)); v[li + f[0]] = t.slice(w.s + 1, w.e).trim(); } }
    const pk = ln.filter(f => f[5] && f[5].k); if (pk.length) { const w = b.words.find(w => w.L === pk[0][1]); if (w) { const s = t.slice(w.s + 1, w.e).trim().padStart(pk.length * 2, '0'); pk.forEach((f, k) => v[li + f[0]] = String(+s.slice(k * 2, k * 2 + 2))); } }
    if (c.g === 'G07.1') { const m = /G0?7\.1\s*([CU])\s*([\d.]+)/i.exec(t); if (m) { v['0ax'] = m[1].toUpperCase(); v['0rr'] = m[2]; } }
    if (c.g === 'G140') { const m = /\[([^\]]*)\]/.exec(t); if (m) v['0txt'] = m[1]; }
  });
  return v;
}
// Finn syklus på linjen
function at(lines, i) {
  const G = t => NC.parse(t).G, has = (t, g) => G(t).includes(+g.slice(1));
  for (const c of C) {
    const n = c.lines.length; if (!n) continue;
    for (let s = Math.max(0, i - n + 1); s <= i; s++) {
      const seg = lines.slice(s, s + n); if (seg.length < n) continue;
      if (c.g === 'G130') { if (has(seg[1], 'G130')) return { c, s, n }; continue; }
      if (c.g === 'G148') { if (has(seg[0], 'G148')) return { c, s, n }; continue; }
      if (c.g === 'G12') { if (G(seg[0]).some(g => g === 12 || g === 13) && /I/i.test(NC.strip(seg[0]).code)) return { c, s, n }; continue; }
      if (seg.every(t => has(t, c.g)) && (n === 1 || NC.parse(seg[n - 1]).words.some(w => w.L === 'P'))) return { c, s, n };
    }
  }
  return null;
}
self.CYCLES = { list: C, build, read, at };
})();
