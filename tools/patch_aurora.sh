#!/bin/bash
# Wendet patches/aurora/*.patch auf ref/aurora-wiicompiled an. Schon angewendete Patches werden uebersprungen.
set -euo pipefail
cd "$(dirname "$0")/.."
for patch in "$PWD"/patches/aurora/*.patch; do
  if git -C ref/aurora-wiicompiled apply --reverse --check "$patch" 2>/dev/null; then
    continue
  fi
  git -C ref/aurora-wiicompiled apply "$patch" || { echo "Aurora-Patch passt nicht: $patch"; exit 1; }
  echo "Aurora-Patch angewendet: $(basename "$patch")"
done
