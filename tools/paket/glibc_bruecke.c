/* Die fertige Dawn-Bibliothek ist gegen glibc 2.38 oder neuer gebaut. Damit das Paket auch auf 2.35 laeuft, stehen die vier
   dort neuen Namen hier. Einziger Unterschied: die neuen Fassungen lesen zusaetzlich Zahlen mit 0b. */
#undef _GNU_SOURCE
#include <stdlib.h>
long __isoc23_strtol(const char *text, char **end, int base) { return strtol(text, end, base); }
unsigned long __isoc23_strtoul(const char *text, char **end, int base) { return strtoul(text, end, base); }
long long __isoc23_strtoll(const char *text, char **end, int base) { return strtoll(text, end, base); }
unsigned long long __isoc23_strtoull(const char *text, char **end, int base) { return strtoull(text, end, base); }
