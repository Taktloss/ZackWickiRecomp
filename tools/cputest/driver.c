// Laeuft im Gast: ruft jeden Test mit jeder Eingabe auf und gibt die Ergebnisse aus.
// Dolphin: Text ueber die serielle Schnittstelle (EXI-UART) ins Log. qemu: Rohdaten auf stdout.
typedef unsigned int u32;
typedef struct { u32 address, rows, count, stride, modes, qemu; } Test;

#ifdef QEMU
__asm__(".globl _start\n_start:\n li 0,0\n stwu 1,-64(1)\n bl run\n");
static void Emit(const void* data, u32 size) {
    while (size) {
        register u32 r0 __asm__("r0") = 4;
        register u32 r3 __asm__("r3") = 1;
        register const void* r4 __asm__("r4") = data;
        register u32 r5 __asm__("r5") = size;
        __asm__ volatile("sc" : "+r"(r0), "+r"(r3), "+r"(r4), "+r"(r5) : : "cr0", "ctr", "memory",
                         "r6", "r7", "r8", "r9", "r10", "r11", "r12");
        data = (const char*)data + r3;
        size -= r3;
    }
}
static void Finish(void) { __asm__ volatile("li 0,1\n li 3,0\n sc"); }
#else
__asm__(".globl _start\n_start:\n"
        " lis 1,0x8070\n li 0,0\n stwu 0,-64(1)\n"
        " mfmsr 3\n ori 3,3,0x2000\n mtmsr 3\n isync\n"
        " lis 3,0xA000\n mtspr 920,3\n isync\n"  // HID2: Paired Singles und psq_l/psq_st
        " li 3,0\n mtspr 912,3\n bl run\n");
#define EXI(n) (*(volatile u32*)(0xCC006800u + (n)))
static void Word(u32 value) {
    EXI(0x10) = value;
    EXI(0x0C) = 0x35;
    while (EXI(0x0C) & 1) {}
}
static void Line(const u32* words, u32 count) {
    EXI(0) = 0x130;
    Word(0xA0010000u);
    for (u32 i = 0; i < count; ++i)
        for (int half = 16; half >= 0; half -= 16) {
            u32 text = 0;
            for (int shift = 12; shift >= 0; shift -= 4) {
                u32 digit = words[i] >> (half + shift) & 15;
                text = text << 8 | (digit < 10 ? '0' + digit : 'a' + digit - 10);
            }
            Word(text);
        }
    Word(0x3B3B3B0Du);  // ";;;\r" schliesst die Zeile ab
    EXI(0) = 0;
}
static void Emit(const void* data, u32 size) {
    for (u32 at = 0; at < size; at += 64) Line((const u32*)data + at / 4, 16);
}
static void Finish(void) {
    static const u32 end[2] = {0xE0D0E0D0u, 0xE0D0E0D0u};
    Line(end, 2);
    for (;;) {}
}
#endif

void run(void) {
    u32* out = (u32*)OUTPUT;
    u32 count = *(const u32*)INDEX;
    const Test* test = (const Test*)(INDEX + 4);
    for (u32 i = 0; i < count; ++i, ++test)
        for (u32 mode = 0; mode < test->modes; ++mode)
            for (u32 row = 0; row < test->count; ++row, out += 16) {
#ifdef QEMU
                if (!test->qemu || mode) continue;
#endif
                for (int k = 0; k < 16; ++k) out[k] = 0;
                if (mode) __asm__ volatile("mtfsfi 7,4");  // NI: Subnormale werden zu 0
                else __asm__ volatile("mtfsfi 7,0");
                ((void (*)(u32, u32*))test->address)(test->rows + row * test->stride, out);
                __asm__ volatile("" : : : "memory", "cr0", "cr1", "cr2", "cr3", "cr4", "cr5", "cr6", "cr7", "xer",
                                 "f0", "f1", "f2", "f3", "f4", "f5", "f6");
            }
    Emit((const void*)OUTPUT, (u32)out - OUTPUT);
    Finish();
}
