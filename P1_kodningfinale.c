#include <windows.h>   /* Åbner op for COM-port, Sleep og GetTickCount */
#include <stdio.h>     /* Åbner op for printf, fopen, fprintf funktionerne */
#include <time.h>      /* dato og klokkeslag */
#include <conio.h>     /* _kbhit (Keyboardhit bruges i forhold til en taste), _getch (getcharacther anvendes til at identificere knappen)   */

#define PORT         "\\\\.\\COM7"
#define FILNAVN      "resultater_brugbare.csv"
#define OPSUMMERING  "opsummering_brugbar.txt"
#define OPSUM_CSV    "opsummering_brugbar.csv"

/* Arduinoens Sensorer pins  */
#define PIN_A        2       /* Sensor A (yderst)  */
#define PIN_B        3       /* Sensor B (inderst) */

/*  Firmata-kommandoer (protokollen StandardFirmata forstaar) */
#define FIRMATA_DIGITAL_BESKED   0x90   /* Arduino sender en besked videre til PC, med tilstanden af 8 pins */
#define FIRMATA_RAPPORTER_PORT   0xD0   /* PC beder Arduionen om at sende aendringer paa en port  */
#define FIRMATA_SAET_PIN_MODE    0xF4   /* PC til Arduino: En en pin paa Arduionen kan bruges, som input/outpuy. Indput er naar den skal lytte efter singal og output er naar den skal sende stroom ud. Her saettes pin 2 og 3 til input */
#define FIRMATA_SYSEX_START      0xF0   /* Starter paa en laengere besked */
#define FIRMATA_SYSEX_SLUT       0xF7   /* Slutter paa en laengere besked */
#define FIRMATA_INPUT_PULLUP     0x0B   /* Pin-mode: input med intern pull-up. Dette er for Pin 2 og 3, som bruges i forhold til sensorernes HIGH og LOW funktion */

/*  Indstillinger for algoritmen */
#define N0           0       /* Antallet af personer i lokalet ved start */
#define FILTER_MS    10      /* Et helt nyt signal skal vare 10 ms for at taelle (dette fjerner stoej) */
#define HOLD_MS      300     /* Her skal en sensor regnes som brudt 0,3 sek. efter den sidst har set noget */
#define TIMEOUT_MS   2000    /* Det er den maskimale tid fra den ene sensor til den anden sensor */
#define BLOKERET_MS  3000    /* Den maskiamle tid en sensor maa vaere blokeret efter dens optaelling */

/* Tilstanden hos prototypens systyem */
#define KLAR          0      /* KLAR tilstanden venter paa en person */
#define A_FOERST      1      /* A_Forest er den tilstand for sensor A, som blev brudt foerst */
#define B_FOERST      2      /* B_Forest er den tilstand for sensor B, som blev brudt foerst */
#define VENT_PAA_FRI  3      /* Personen er talt, hvilket betyder at programmet venter paa at begge er fri */

/*  Globale variabler  */
 /* Integeren gemmer om sensoren A og B ser noget , hvilket Arduinoen sender videre til C programmet i forhold til hvornaar den er blevet set (1 = ser noget) */
int maaltA = 0, maaltB = 0;            


/* long long viser eksta storeheltalstype, hvilket kan indeholded op til ca 18 trillioner tal ud fra en 64 bit. */
/* Unsigned er med til at fortaelle computeren at tallene aldrig maa vaaer negatyivt */

unsigned long long skiftA = 0;           /* Tidspunkt hvor maalingen fra A sidst skiftede */
unsigned long long skiftB = 0;           /* Tidspunkt hvor maalingen fra B sidst skiftede */
int raaA = 0, raaB = 0;                  /* Det er tilstanden efter den er filtreret */
int forrigeA = 0, forrigeB = 0;          /* Den tilstand der er i forrige gennemloeb */
unsigned long long sidstSetA = 0;        /* Det sidste tidspunkt A saa noget */
unsigned long long sidstSetB = 0;        /* Det sidste tidspunkt B saa noget */
int tilstand = KLAR;                     /*Her er tilstanden KLAR og venter på en person. Variablen tilstand gemmer tilstanden programmet er I.*/
unsigned long long startTid = 0;         /* Tidspunkt for seneste tilstandsskift */
unsigned long long programStart = 0;     /* Denne kode gemmer programmets start. tid_s bruges til at beregne tiden*/
int foersteBesked = 1;                   /* 1 indtil Arduinoen har sendt foerste maaling */

int indgaaende = 0;                      /* I(t) */
int udgaaende  = 0;                      /* U(t) */

FILE *fil = NULL;                        /* Dette pointer til CSV filen: resultater_brugbare.csv */


/* Dette Gemmer dato og klokkeslaet som tekst */
void  hentTidspunkt(char *tekst, int stoerrelse, const char *format) { 
    time_t nu = time(NULL); 
    /*time_t koden anvendes i forhold til at hente tid til computeren. Null anvendes til at hentez og retunere tiden, men gemmer det ikke.*/
    strftime(tekst, stoerrelse, format, localtime(&nu));
    /*lokal tid omregnes ved brug af locatime, hvorimod strftime laver den om til tekst i det valgte format.*/
}


/* Registrerer en passage: beregner N og gemmer en linje i CSV-filen */
void registrerPassage(const char *retning, unsigned long long nu) {
    int N = N0 + indgaaende - udgaaende;              /* N(t) = N0 + I(t) - U(t) */ 
    long tid = (long)((nu - programStart) / 1000);   
     /* Antal sekunder siden programmets start hvilket er tid_s */
    char dato[11];          /*danner plads til dato, som tekst*/
    char klokken[9];        /*Danner plads til klokken som tekst*/

    hentTidspunkt(dato,    sizeof(dato),    "%d-%m-%Y"); /*HentTidspunkt tager udgangspunkt char "dato" og viser datoen ud fra %d-%mn-%y*/
    hentTidspunkt(klokken, sizeof(klokken), "%H:%M:%S"); /*HentTidspunkt tager udgangspunkt i char "klokken" og danner et klokkeslag ud fra %H:%M:%S*/

    if (fil != NULL) { /*Tjekker om CSV-filen er aaben i forhold til at skrive i den*/
        fprintf(fil, "%s;%s;%ld;%s;%d;%d;%d\n", 
                dato, klokken, tid, retning, indgaaende, udgaaende, N); 
                /*Der skrives en linje i CSV-filen, som adskilles af en semikolon*/
        fflush(fil); /*ffflush gemmer linejn i filen med det samme så der ikke er tabes data.*/
    }
    printf("%s  %ld;%s;%d;%d;%d\n", klokken, tid, retning, indgaaende, udgaaende, N);
    /*Her vises tid, klokkeslag og passagen af folk der går ind og ud variernede på retningerne*/
}


/* Her sendes der en kommando til Arduinoen (3 bytes) */
void sendKommando(HANDLE port, unsigned char b1, unsigned char b2, unsigned char b3) {
    unsigned char besked[3] = { b1, b2, b3 };         /* Her samles de 3 bytes til en besked */
    DWORD antalSkrevet;                               /* DWORD ser hvor mange bytes der blev sendt */
    WriteFile(port, besked, 3, &antalSkrevet, NULL);  /* Denne besked sendes til Arduinoen ved brug af COM-porten */
}


/* Her behandles en besked fra Arduinoen. Variablen bits indeholder tilstanden af pin 0-7,
   hvor bit 2 er pin 2 og bit 3 er pin 3 */
void behandlPins(int bits, unsigned long long nu) {
    int a = !((bits >> PIN_A) & 1);
    int b = !((bits >> PIN_B) & 1);
    /* >> rykker bitten for pin 2 og 3 ned paa foerste plads, og & 1 tager kun den ene bit.
       IR-08H giver LOW naar den ser noget, derfor vendes vaerdien om med ! saa 1 = ser noget */

    if (a != maaltA) { maaltA = a; skiftA = nu; }   /* Hvis sensor A har skiftet, gemmes den nye vaerdi og tidspunktet */
    if (b != maaltB) { maaltB = b; skiftB = nu; }   /* Det samme sker for sensor B */

    if (foersteBesked) {
        /* Dette koeres kun ved den foerste besked fra Arduinoen, saa der ikke taelles en person ved opstart */
        raaA = forrigeA = a;
        raaB = forrigeB = b;
        foersteBesked = 0;          /* Her saettes den til 0, saa denne del ikke koeres igen */
        printf("Sensorer ved start: A=%d B=%d\n", a, b);
        if (a || b) {               /* Hvis en af sensorerne ser noget allerede ved start, gives der en advarsel */
            printf("ADVARSEL: En sensor ser noget ved start - fjern det der er foran den\n");
        }
    }
}


/* Her laeses beskederne fra Arduinoen en byte ad gangen.
   En besked med sensorernes tilstand bestaar af 3 bytes: 0x90 og to bytes med data */
void behandlByte(unsigned char byte, unsigned long long nu) {
    static int kommando = 0;       /* Dette gemmer den kommando der er ved at blive modtaget */
    static int data[2];            /* Her gemmes de to bytes med data */
    static int antalData = 0;      /* Dette taeller hvor mange bytes med data der er modtaget */
    static int iSysex = 0;         /* Denne er 1 mens en lang besked springes over */
    /* static betyder at variablerne husker deres vaerdi mellem hver gang funktionen kaldes */

    if (iSysex) {                  /* Hvis der er en lang besked, springes den over indtil slut-byten kommer */
        if (byte == FIRMATA_SYSEX_SLUT) {
            iSysex = 0;
        }
        return;
    }
    if (byte == FIRMATA_SYSEX_START) {   /* Her starter en lang besked, fx Arduinoens navn ved opstart */
        iSysex = 1;
        return;
    }
    if (byte >= 0x80) {            /* Bytes paa 0x80 eller over er en ny kommando */
        kommando = byte;
        antalData = 0;
        return;
    }
    if (kommando == 0) {           /* Hvis der kommer data uden en kommando, ignoreres det */
        return;
    }

    data[antalData] = byte;        /* Her gemmes byten med data */
    antalData++;
    if (antalData == 2) {          /* Naar begge bytes med data er modtaget, er beskeden faerdig */
        if (kommando == FIRMATA_DIGITAL_BESKED) {
            int bits = data[0] | (data[1] << 7);   /* De to bytes saettes sammen til tilstanden af pin 0-7 */
            behandlPins(bits, nu);
        }
        kommando = 0;
        antalData = 0;
    }
}


/* Dette er filteret, hvor et nyt signal foerst godkendes naar det har varet FILTER_MS.
   Paa den maade bliver korte forstyrrelser ikke set som en person */
void filtrerSignaler(unsigned long long nu) {
    if (maaltA != raaA && nu - skiftA >= FILTER_MS) {   /* Hvis A har skiftet og det har varet 10 ms */
        raaA = maaltA;
    }
    if (maaltB != raaB && nu - skiftB >= FILTER_MS) {   /* Det samme for sensor B */
        raaB = maaltB;
    }
}


/* Her er selve algoritmen, som koeres hele tiden og bestemmer IND eller UD ud fra
   raekkefoelgen sensorerne bliver aktiveret i */
void opdaterAlgoritme(unsigned long long nu) {
    if (raaA) {                    /* Hvis sensor A ser noget, gemmes tidspunktet */
        sidstSetA = nu;
    }
    if (raaB) {                    /* Det samme for sensor B */
        sidstSetB = nu;
    }
    int a = raaA || (sidstSetA != 0 && nu - sidstSetA < HOLD_MS);
    int b = raaB || (sidstSetB != 0 && nu - sidstSetB < HOLD_MS);
    /* Dette er hold-tiden, hvor en sensor stadig regnes som aktiveret i 0,3 sek. efter den sidst saa noget */

    int nyA = a && !forrigeA;
    int nyB = b && !forrigeB;
    /* Her reageres der kun i det oejeblik en sensor gaar fra fri til aktiveret */

    if (tilstand == KLAR) {
        if (nyA && !b) {           /* Sensor A blev aktiveret foerst */
            tilstand = A_FOERST;
            startTid = nu;
        } else if (nyB && !a) {    /* Sensor B blev aktiveret foerst */
            tilstand = B_FOERST;
            startTid = nu;
        }
    }
    else if (tilstand == A_FOERST) {
        if (nyB) {                                  /* A og derefter B, hvilket betyder IND */
            indgaaende++;
            registrerPassage("IND", nu);
            tilstand = VENT_PAA_FRI;
            startTid = nu;
        } else if (nu - startTid > TIMEOUT_MS) {   /* B kom ikke inden for 2 sek., saa personen vendte om */
            tilstand = KLAR;
        }
    }
    else if (tilstand == B_FOERST) {
        if (nyA) {                                  /* B og derefter A, hvilket betyder UD */
            udgaaende++;
            registrerPassage("UD", nu);
            tilstand = VENT_PAA_FRI;
            startTid = nu;
        } else if (nu - startTid > TIMEOUT_MS) {   /* A kom ikke inden for 2 sek., saa personen vendte om */
            tilstand = KLAR;
        }
    }
    else if (tilstand == VENT_PAA_FRI) {
        if (!a && !b) {                             /* Begge sensorer er fri, saa personen er helt forbi */
            tilstand = KLAR;
        } else if (nu - startTid > BLOKERET_MS) {  /* Hvis en sensor er blokeret i over 3 sek., startes der forfra */
            printf("ADVARSEL: En sensor har vaeret blokeret i over 3 sek\n");
            tilstand = KLAR;
        }
    }

    forrigeA = a;                  /* Her gemmes tilstanden til naeste gennemloeb */
    forrigeB = b;
}


/* Her skrives opsummeringen, hvilket bruges baade til skaermen og til en fil */
void skrivOpsummering(FILE *ud, const char *start, const char *slut) {
    int N = N0 + indgaaende - udgaaende;     /* N beregnes en sidste gang */
    fprintf(ud, "\n========== OPSUMMERING ==========\n");
    fprintf(ud, " Start                 : %s\n", start);
    fprintf(ud, " Slut                  : %s\n", slut);
    fprintf(ud, "---------------------------------\n");
    fprintf(ud, " Registreret IND  (I)  : %d\n", indgaaende);
    fprintf(ud, " Registreret UD   (U)  : %d\n", udgaaende);
    fprintf(ud, " Passager i alt        : %d\n", indgaaende + udgaaende);
    fprintf(ud, " Personer i lokalet (N): %d\n", N);
    fprintf(ud, "=================================\n");
}


int main(void) {
    /* Her aabnes forbindelsen til Arduinoen, saa der baade kan laeses og skrives */
    HANDLE port = CreateFileA(PORT, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (port == INVALID_HANDLE_VALUE) {   /* Hvis porten ikke kan aabnes, stopper programmet */
        printf("Kunne ikke aabne porten. Er Arduinoen sat i, og er Arduino IDE lukket?\n");
        return 1;
    }

    /* Her indstilles porten, hvor StandardFirmata bruger 57600 baud */
    DCB indstillinger = {0};
    indstillinger.DCBlength = sizeof(indstillinger);
    GetCommState(port, &indstillinger);
    indstillinger.BaudRate    = CBR_57600;
    indstillinger.ByteSize    = 8;
    indstillinger.StopBits    = ONESTOPBIT;
    indstillinger.Parity      = NOPARITY;
    indstillinger.fDtrControl = DTR_CONTROL_ENABLE;
    SetCommState(port, &indstillinger);

    /* Dette giver en kort ventetid, saa algoritmen koerer ofte, ogsaa naar der ikke kommer data */
    COMMTIMEOUTS ventetid = {0};
    ventetid.ReadIntervalTimeout        = MAXDWORD;
    ventetid.ReadTotalTimeoutMultiplier = 0;
    ventetid.ReadTotalTimeoutConstant   = 10;
    SetCommTimeouts(port, &ventetid);

    /* Arduinoen genstarter naar porten aabnes, derfor ventes der 2,5 sek. */
    printf("Venter paa Arduinoen...\n");
    Sleep(2500);

    /* Her fortaelles Arduinoen at pin 2 og 3 er input, og at den skal sende aendringer */
    sendKommando(port, FIRMATA_SAET_PIN_MODE, PIN_A, FIRMATA_INPUT_PULLUP);
    sendKommando(port, FIRMATA_SAET_PIN_MODE, PIN_B, FIRMATA_INPUT_PULLUP);
    sendKommando(port, FIRMATA_RAPPORTER_PORT | 0, 1, 0);   /* port 0 er pin 0-7, og 1 betyder taendt */

    /* Her aabnes CSV-filen, og hvis filen er ny, skrives overskriften */
    int nyFil;
    FILE *test = fopen(FILNAVN, "r");     /* Tjekker om filen findes i forvejen */
    if (test == NULL) {
        nyFil = 1;
    } else {
        nyFil = 0;
        fclose(test);
    }
    fil = fopen(FILNAVN, "a");            /* "a" betyder at der skrives i slutningen af filen */
    if (fil == NULL) {
        printf("Kunne ikke aabne %s\n", FILNAVN);
        CloseHandle(port);
        return 1;
    }
    if (nyFil) {
        fprintf(fil, "dato;klokkeslaet;tid_s;retning;I;U;N\n");
        fflush(fil);
    }

    /* Her gemmes starttidspunktet, og programmet starter */
    char start[20];
    char slut[20];
    hentTidspunkt(start, sizeof(start), "%d-%m-%Y %H:%M:%S");
    programStart = (unsigned long long)GetTickCount();
    printf("Forbundet - tryk q for at stoppe og se opsummeringen\n");
    printf("tid_s;retning;I;U;N\n");

    /* Dette er hovedloekken, hvor der laeses data og algoritmen koeres */
    unsigned char byte;
    DWORD antalLaest;
    int koerer = 1;
    int advaret = 0;

    while (koerer) {
        if (_kbhit()) {                   /* Tjekker om der er trykket paa en tast */
            int tast = _getch();
            if (tast == 'q' || tast == 'Q') {   /* Hvis det er q, stopper loekken */
                koerer = 0;
            }
        }

        unsigned long long nu = (unsigned long long)GetTickCount();   /* Tiden lige nu i millisekunder */

        while (ReadFile(port, &byte, 1, &antalLaest, NULL) && antalLaest == 1) {
            behandlByte(byte, nu);        /* Her laeses alle de bytes der er klar fra Arduinoen */
        }

        if (foersteBesked && !advaret && nu - programStart > 5000) {
            /* Hvis Arduinoen ikke har svaret efter 5 sek., gives der en advarsel */
            printf("ADVARSEL: Intet svar fra Arduinoen. Er StandardFirmata uploadet?\n");
            advaret = 1;
        }

        if (!foersteBesked) {
            /* Algoritmen koeres hver gang, ogsaa naar der ikke kom nye data, saa tidsgraenserne virker */
            filtrerSignaler(nu);
            opdaterAlgoritme(nu);
        }
    }

    /* Her vises opsummeringen paa skaermen og gemmes i en fil */
    hentTidspunkt(slut, sizeof(slut), "%d-%m-%Y %H:%M:%S");
    skrivOpsummering(stdout, start, slut);

    FILE *opsum = fopen(OPSUMMERING, "a");
    if (opsum != NULL) {
        skrivOpsummering(opsum, start, slut);
        fclose(opsum);
        printf("Opsummeringen er gemt i %s\n", OPSUMMERING);
    }

    /* Her gemmes opsummeringen som en raekke i en CSV-fil, saa den kan aabnes i Excel */
    int nyCsv;
    FILE *csvTest = fopen(OPSUM_CSV, "r");
    if (csvTest == NULL) {
        nyCsv = 1;
    } else {
        nyCsv = 0;
        fclose(csvTest);
    }
    FILE *csv = fopen(OPSUM_CSV, "a");
    if (csv != NULL) {
        if (nyCsv) {
            fprintf(csv, "start;slut;IND;UD;passager;N\n");
        }
        fprintf(csv, "%s;%s;%d;%d;%d;%d\n", start, slut,
                indgaaende, udgaaende, indgaaende + udgaaende, N0 + indgaaende - udgaaende);
        fclose(csv);
    }

    fclose(fil);                          /* Her lukkes CSV-filen og porten til sidst */
    CloseHandle(port);
    return 0;
}