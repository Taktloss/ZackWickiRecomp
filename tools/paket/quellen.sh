#!/bin/bash
# Quelltext zu den Paketen (GPL-3.0) nach work/paket/ZackWiki-Quellen.tar.xz, gehoert bei einer Weitergabe daneben. Stand ist der letzte Commit.
set -euo pipefail
cd "$(dirname "$0")/../.."
[ -z "$(git status --porcelain)" ] || echo "Achtung: Aenderungen ohne Commit fehlen in ZackWiki-Quellen.tar.xz"
# Ohne die Testdaten fuer Mario Kart aus der Vorlage: Herkunft und Lizenz sind nicht belegt, zum Bauen braucht sie niemand
git archive --prefix=ZackWiki-Quellen/ HEAD . ':(exclude,glob)engine/wiicompiled/translator/tests/**/RetroWfcPayload/binary/*' | xz -T2 > work/paket/ZackWiki-Quellen.tar.xz
