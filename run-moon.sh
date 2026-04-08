#!/bin/bash

args=("$@")

for i in "${!args[@]}"; do
    if [[ -f "${args[$i]}" ]]; then
        tmpfile=$(mktemp /tmp/mXXXXXX.moon)
        cp "${args[$i]}" "$tmpfile"
        args[$i]="$tmpfile"
        break
    fi
done

./moon_fixed "${args[@]}"
status=$?

if [[ -n "$tmpfile" && -f "$tmpfile" ]]; then
    rm -f "$tmpfile"
fi

exit $status