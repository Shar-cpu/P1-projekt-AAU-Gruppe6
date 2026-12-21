
#define main rigtig_main          /* Her omdoebes main i P1_kodningfinale.c, saa den ikke bruges */
#include "P1_kodningfinale.c"     /* Dette henter alle funktionerne fra programmet */
#undef main

unsigned long long T = 1000000;   /* Dette er den simulerede tid i millisekunder */

/* Her laves den samme besked som Arduinoen sender med sensorernes tilstand (1 = ser noget) */
void sendSensor(int a, int b) {
    int bits = 0x03 | (a ? 0 : 1 << 2) | (b ? 0 : 1 << 3);   /* Pin 2 og 3 saettes LOW naar en sensor ser noget */
    behandlByte(0x90, T);                                     /* Beskeden sendes som 3 bytes til behandlByte */
    behandlByte(bits & 0x7F, T);
    behandlByte((bits >> 7) & 1, T);
}

/* Her lader funktionen tiden gaa i ms, hvor filteret og algoritmen koeres hvert 5. ms
   ligesom i programmets hovedloekke */
void koer(unsigned long ms) {
    unsigned long long start = T;
    while (T - start < ms) {
        filtrerSignaler(T);
        opdaterAlgoritme(T);
        T += 5;
    }
}

/* Dette er en person der gaar ind: foerst A, saa A og B, saa B og til sidst ingen af dem */
void ind(void) { sendSensor(1,0); koer(200); sendSensor(1,1); koer(200); sendSensor(0,1); koer(200); sendSensor(0,0); koer(800); }

/* Dette er en person der gaar ud, hvilket er den omvendte raekkefoelge */
void ud(void)  { sendSensor(0,1); koer(200); sendSensor(1,1); koer(200); sendSensor(1,0); koer(200); sendSensor(0,0); koer(800); }

int main(void) {
    fil = stdout;                 /* Passagerne vises paa skaermen i stedet for at gemmes i en fil */
    programStart = T;
    sendSensor(0,0); koer(500);   /* Ved start er begge sensorer fri */

    printf("Test 1: fem runder med 2 ind og 1 ud\n");
    for (int r = 1; r <= 5; r++) { ind(); ind(); ud(); }   /* Her koeres de 5 runder */

    printf("Test 2: en person vender om ved A og ved B\n");
    sendSensor(1,0); koer(400); sendSensor(0,0); koer(2500);   /* Kun A aktiveres, hvilket ikke skal taelles */
    sendSensor(0,1); koer(300); sendSensor(0,0); koer(2500);   /* Kun B aktiveres, hvilket ikke skal taelles */

    printf("Test 3: korte forstyrrelser paa 5 ms\n");
    for (int i = 0; i < 10; i++) { sendSensor(1,0); koer(5); sendSensor(0,0); koer(100); }   /* Disse skal ignoreres af filteret */
    koer(2500);

    printf("\nResultat:  I=%d  U=%d  N=%d\n", indgaaende, udgaaende, N0 + indgaaende - udgaaende);
    printf("Forventet: I=10 U=5  N=5\n");
    return 0;
}
