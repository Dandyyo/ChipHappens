#!/bin/bash
# Bygger og kjører testene: tests/kjor.sh [gruppe eller navn …]. Se tests/kjor.py for alt som finnes, eller kjør med --liste
exec python3 "$(dirname "$0")/kjor.py" "$@"
