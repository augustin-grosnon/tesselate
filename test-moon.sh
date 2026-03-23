#!/bin/bash

MOON=./Documents/moon/source/moon
MOON_FILES=./Test/Output/Codegen/Valid/*.moon

if [ ! -f "$MOON" ]; then
    echo "Error: Moon interpreter not found at $MOON"
    echo "Compile it first: cd Documents/moon/source && gcc -o moon moon.c"
    exit 1
fi

for file in $MOON_FILES; do
    if [ -f "$file" ]; then
        echo "========================================"
        echo "Testing: $file"
        echo "========================================"
        $MOON "$file"
        echo ""
    fi
done
