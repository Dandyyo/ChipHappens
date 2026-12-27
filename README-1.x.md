# NC Editor

Én kodebase for Windows, Linux og nettleser. Alt i `app/` er felles, `desktop/` er skallet rundt (Electron).

    app/engine.js   parser, Macro B-tolk, baneberegning, differanse, tekstoperasjoner (uten grensesnitt)
    app/plot.js     plott XY, ZX, YZ og 3D
    app/lang.js     oppslagsverk for G/M-koder, funksjoner og variabler
    app/app.js      grensesnitt
    test/           tester for motoren: node test/t.js og node test/mt.js , node test/liste.js, node test/cnc4me.js (trenger eksemplene fra github.com/cnc4me/macro-programming-examples)

## Bygge selv (Node.js 22 eller nyere)

    cd desktop
    npm install
    npm start            # kjør uten å bygge
    npm run dist:win     # dist/NC-Editor-1.5.3-Windows.exe
    npm run dist:linux   # dist/NC-Editor-1.5.3-Linux.AppImage

## Linux

    chmod +x NC-Editor-1.5.3-Linux.AppImage
    ./NC-Editor-1.5.3-Linux.AppImage

Mangler FUSE (f.eks. nyere Ubuntu): installer `libfuse2`/`libfuse2t64`, eller start med `--appimage-extract-and-run`.

Tredjepart: CodeMirror 5 (MIT), Barlow og JetBrains Mono (SIL OFL), Electron (MIT).
