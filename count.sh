#!/bin/bash
dir="${1:-.}"
find "$dir" -type f \( -name "*.c" -o -name "*.h" -o -name "*.asm" \) -print0 | xargs -0 cat | wc -l
