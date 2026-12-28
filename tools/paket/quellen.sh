#!/bin/bash
# Quelltext zu den Paketen (GPL-3.0) nach work/paket/ZackWiki-Quellen.tar.xz, gehoert bei einer Weitergabe daneben. Stand ist der letzte Commit.
set -euo pipefail
cd "$(dirname "$0")/../.."
[ -z "$(git status --porcelain)" ] || echo "Achtung: Aenderungen ohne Commit fehlen in ZackWiki-Quellen.tar.xz"
git archive --prefix=ZackWiki-Quellen/ HEAD | xz -T2 > work/paket/ZackWiki-Quellen.tar.xz
