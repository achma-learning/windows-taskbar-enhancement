#!/bin/sh
# The prayer times of prayer-tray.cpp against the page's own JavaScript, for
# every city and every day of a year. Needs g++ and node.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
{   echo '#include <math.h>'; echo '#include <stdio.h>'
    sed -n '/^namespace pt {/,/^} \/\/ namespace pt/p' src/prayer-tray.cpp
    cat <<'C'
int main() {
    double la, lo; int id, y, m, d, tz, o[6];
    while (scanf("%d %lf %lf %d %d %d %d", &id, &la, &lo, &y, &m, &d, &tz) == 7) {
        pt::times(y, m, d, la, lo, tz, o);
        printf("%d %d-%d-%d", id, y, m, d);
        for (int i = 0; i < 6; i++) printf(" %d", o[i]);
        printf("\n");
    }
}
C
} > build/times.cpp
g++ -O2 build/times.cpp -o build/times
node tests/times.js in > build/in.txt
build/times < build/in.txt | tr -d '\r' > build/cpp.txt
node tests/times.js out > build/js.txt
cmp build/cpp.txt build/js.txt && echo "times: $(wc -l < build/js.txt) city-days, identical"
