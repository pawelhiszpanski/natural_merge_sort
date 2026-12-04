#include <iostream>
#include <fstream>
#include <string>
#include <cstdlib>
#include <ctime>

using namespace std;

const int PAGE_SIZE = 50;
const int REC_MIN_VAL = 1;
const int REC_MAX_VAL = 100;

struct Record {
    int a;
    int b;
    int c;
};

long long gcd(long long a, long long b) {   // najwiekszy wspolny dzielnik
    while (b != 0) {
        long long r = a % b;
        a = b;
        b = r;
    }
    return a;
}

long long lcmKey(Record r) {    // najmniejsza wspolna wielokrotnosc - klucz sortowania
    long long a = abs(r.a);
    long long b = abs(r.b);
    long long c = abs(r.c);

    if (a == 0 || b == 0 || c == 0)
        return 0;

    long long lcmAB = (a / gcd(a, b)) * b;
    long long lcmABC = (lcmAB / gcd(lcmAB, c)) * c;
    return lcmABC;
}

bool lessOrEqual(Record left, Record right) {       // porownanie rekordow po kluczu NWW
    return lcmKey(left) <= lcmKey(right);           // true -> kontynuacja serii
}

class Tape {
public:
    string path;                // sciezka do pliku
    fstream stream;             // uchwyt do pliku
    bool writing;               // zapis = true, odczyt = false
    Record buffer[PAGE_SIZE];   // bufor na PAGE_SIZE rekordow
    int bufferCount;            // ile rekordow aktualnie w ram
    int bufferPosition;         // aktualnie odczytywany rekord w ram
    int diskReads;              // liczba fizycznych odczytow z dysku
    int diskWrites;             // liczba fizycznych zapisow na dysk

    Tape(string p) {
        path = p;
        writing = false;
        bufferCount = 0;
        bufferPosition = 0;
        diskReads = 0;
        diskWrites = 0;
    }

    ~Tape() {
        if (stream.is_open())
            stream.close();
    }

    void beginWriting() {
        close();                    // close() zapobiera utracie danych przez flushPage
        stream.clear();
        stream.open(path.c_str(), ios::binary | ios::out | ios::trunc);     // trunc czysci plik
        if (!stream.is_open()) {
            cout << "Blad otwarcia pliku do zapisu: " << path << "\n";
            exit(1);
        }
        writing = true;
    }

    void beginReading() {
        close();                    // close() zapobiera utracie danych przez flushPage
        stream.clear();
        stream.open(path.c_str(), ios::binary | ios::in);
        writing = false;
    }

    void flushPage() {          // zapisuje caly zapisany bufor na dysk
        stream.write((char*)buffer, sizeof(Record) * bufferCount);
        diskWrites++;
        bufferCount = 0;
    }

    bool readPage() {
        stream.read((char*)buffer, sizeof(Record) * PAGE_SIZE);
        int bytes = stream.gcount();        // liczba znakow odczytana po ostatniej operacji read
        if (bytes == 0)
            return false;
        diskReads++;
        bufferCount = bytes / sizeof(Record);
        bufferPosition = 0;
        return true;                        // jesli cokolwiek odczytane, true
    }

    void writeRecord(Record r) {
        buffer[bufferCount++] = r;
        if (bufferCount == PAGE_SIZE)       // jesli zapelnilismy caly blok -> zapis
            flushPage();
    }

    bool readRecord(Record& r) {
        if (bufferPosition == bufferCount && !readPage())       // jesli np 50 == 50
            return false;
        r = buffer[bufferPosition++];
        return true;
    }

    void close() {                          // przelaczenie trybu tasmy lub zakonczenie fazy distribute/merge
        if (writing && bufferCount != 0)    // jesli pisalismy i bufor nie jest pusty -> zapis reszty (zapobiega utracie rekordow)
            flushPage();
        if (stream.is_open())
            stream.close();
        writing = false;
        bufferCount = 0;
        bufferPosition = 0;
    }

    void finishWriting() {
        if (writing)
            close();
    }

    void finishReading() {
        if (stream.is_open() && !writing)
            close();
    }

    void clearFile() {
        beginWriting();
        finishWriting();            // czysci plik i zamyka
    }

    void resetCounters() {
        diskReads = 0;
        diskWrites = 0;
    }

    void printContents(string label) {
        ifstream file(path.c_str(), ios::binary);
        if (!file) {
            cout << label << ": (pusta)\n";
            return;
        }

        Record page[PAGE_SIZE];
        cout << label << ":\n";
        bool empty = true;
        while (file.read((char*)page, sizeof(Record) * PAGE_SIZE) || file.gcount() > 0) {
            int count = file.gcount() / sizeof(Record);
            for (int i = 0; i < count; i++) {
                if (!empty) cout << " | ";
                cout << "(" << page[i].a << ", " << page[i].b << ", " << page[i].c
                    << "-> NWW=" << lcmKey(page[i]) << ")";
                empty = false;
            }
        }
        if (empty)
            cout << "(pusta)";
        cout << "\n";
    }
};

class NaturalRunReader {        // potrzebne do czytania pojedynczej serii w metodzie merge()
public:
    Tape& tape;
    Record current;
    Record pending;             // pierwszy element nastepnej serii, bo juz go odczytalismy i musimy przechowac
    bool hasCurrent;
    bool hasPending;

    NaturalRunReader(Tape& t) : tape(t), hasCurrent(false), hasPending(false) {}

    // sprawdza czy jakis rekord znajduje sie na tasmie
    bool beginRun() {
        if (hasPending) {
            current = pending;
            hasPending = false;
            hasCurrent = true;
            return true;
        }
        hasCurrent = tape.readRecord(current);      // przypisuje do current i zwraca true/false
        return hasCurrent;
    }

    bool next(Record& r) {
        // zwroci false jesli biezaca seria sie skonczyla
        if (!hasCurrent)
            return false;

        r = current;
        Record nextRec;
        if (!tape.readRecord(nextRec)) {
            // gdy nastepny element nie istnieje
            hasCurrent = false;
        }
        // kiedy istnieje kolejny rekord
        else if (lessOrEqual(current, nextRec)) {       // true to kontynuacja serii
            current = nextRec;          // dopoki kolejny element jest >= poprzedni, czytamy dalej te sama serie
        }
        // tutaj przerywamy serie:
        else {
            // pending dla nastepnej serii jesli jest mniejszy od obecnego
            pending = nextRec;
            // biezaca seria konczy sie jesli nastepny element jest mniejszy
            hasPending = true;
            hasCurrent = false;
        }
        return true;
    }
};

class NaturalMergeSort {
public:
    Tape& t1;
    Tape& t2;
    Tape& t3;
    bool stepMode;
    int phases;

    NaturalMergeSort(Tape& in, Tape& left, Tape& right, bool step)
        : t1(in), t2(left), t3(right), stepMode(step), phases(0) {
    }

    int distribute() {          // rozdziela tasme1 do tasmy2 i tasmy3
        t1.beginReading();
        t2.beginWriting();
        t3.beginWriting();

        Record current;
        bool hasCurrent = t1.readRecord(current);
        bool toLeft = true;
        int serieCount = 0;               // liczba wykrytych serii

        // zapisuje na tasmy t2 i t3 tak dlugo az nie wyczerpie calej tasmy t1
        while (hasCurrent) {
            serieCount++;
            Tape& dest = toLeft ? t2 : t3;      // destination staje sie odpowiednia tasma
            toLeft = !toLeft;

            // prev do sprawdzenia czy seria nadal trwa, trzeba gdzies zapisac jaki rekord ostatnio zapisalismy
            Record prev = current;
            // kazda seria conajmniej jeden element
            dest.writeRecord(current);

            Record nextRec;
            bool split = false;

            // zapisuje do wybranej tasmy az nie napotka mniejszego rekordu
            while (t1.readRecord(nextRec)) {
                if (lessOrEqual(prev, nextRec)) {
                    dest.writeRecord(nextRec);
                    prev = nextRec;
                }
                // jeden warunek zlamania serii bez dodatkowej klasy
                else {
                    // zmiana tasmy lub koniec petli
                    current = nextRec;
                    split = true;
                    break;
                }
            }
            hasCurrent = split;
            // konczy sie gdy split nie uzyska wartosci czyli t1.readRecord zwroci false
        }

        t1.finishReading();
        t2.finishWriting();
        t3.finishWriting();
        return serieCount;
    }

    // merge zwraca liczbe serii powstalych na t1 po scaleniu
    // dzieki temu wiemy czy plik jest posortowany bez dodatkowej dystrybucji
    int merge() {
        t2.beginReading();
        t3.beginReading();
        t1.beginWriting();

        // r2 / r3 - reader tasmy2/3
        // run2 / run3 - czy zostaly jeszcze serie do odczytu? (true/false)
        // has2 / has3 - czy w konkretnej czytanej serii sa jeszce rekordy (true/false)
        // rec2 / rec3 - rekord pobrany do porownania

        // skomplikowana logika czytania z dwoch tasm przeniesiona do osobnej klasy
        NaturalRunReader r2(t2);
        NaturalRunReader r3(t3);
        bool run2 = r2.beginRun();
        bool run3 = r3.beginRun();
        // do current w readerze zapisuje juz pierwszy odczytany rekord

        int mergedRuns = 0;     // licznik serii powstalych na t1

        // dopoki sa nowe serie w t2 lub t3
        while (run2 || run3) {
            mergedRuns++;       // kazda iteracja petli produkuje jedna scalone serie na t1
            Record rec2, rec3;
            // jesli mamy serie na t2, wyciagamy pierwszy rekord do rec2
            bool has2 = run2 && r2.next(rec2);
            bool has3 = run3 && r3.next(rec3);
            // has mowi czy trwa obecna seria

            while (has2 && has3) {
                if (lessOrEqual(rec2, rec3)) {
                    t1.writeRecord(rec2);
                    has2 = r2.next(rec2);
                }
                else {
                    t1.writeRecord(rec3);
                    has3 = r3.next(rec3);
                }
            }

            // jesli elementy zostaly tylko na t2 przepisuje wszystko
            while (has2) {
                t1.writeRecord(rec2);
                has2 = r2.next(rec2);
            }
            // jesli elementy zostaly tylko na t3 przepisujemy wszystko
            while (has3) {
                t1.writeRecord(rec3);
                has3 = r3.next(rec3);
            }

            run2 = r2.beginRun();
            run3 = r3.beginRun();
            // te wywolania przypisuja pending jako pierwsze elementy
        }

        t2.finishReading();
        t3.finishReading();
        t1.finishWriting();

        // czyszczenie plikow do zera
        t2.clearFile();
        t3.clearFile();

        return mergedRuns;
    }

    // przepisuje dane z t2 z powrotem na t1
    // uzywane gdy distribute wykryje ze plik jest juz posortowany (1 seria)
    // wtedy jedyna seria trafia na t2 i trzeba ja przeniesc na t1
    void copyBackFromT2() {
        t2.beginReading();
        t1.beginWriting();
        Record r;
        while (t2.readRecord(r))
            t1.writeRecord(r);
        t2.finishReading();
        t1.finishWriting();
        t2.clearFile();
        t3.clearFile();
    }

    int sort() {
        while (true) {
            int serieCount = distribute();  // rozdziela t1 -> t2, t3

            // jesli tylko 1 seria (lub plik pusty) to dane sa juz posortowane
            if (serieCount <= 1) {
                // po dystrybucji jedyna seria trafia na t2 - przepisujemy z powrotem na t1
                if (serieCount == 1)
                    copyBackFromT2();
                break;
            }

            if (stepMode) {
                // po dystrybucji t1 jest koncepcyjnie puste (dane sa na t2 i t3)
                t1.clearFile();
                printAll("Faza " + to_string(phases + 1) + " - po dystrybucji");
            }

            int mergedRuns = merge();   // scalaj t2 + t3 -> t1
            phases++;                   // jedna faza = dystrybucja + scalanie (zgodnie z wykladem)

            if (stepMode)
                printAll("Faza " + to_string(phases) + " - po scalaniu");

            // jesli scalanie dalo 1 serie, plik jest posortowany - koniec
            if (mergedRuns <= 1)
                break;
        }
        return phases;
    }

    void printAll(string title) {
        cout << "\n" << title << ":\n";
        t1.printContents("Tasma 1");
        t2.printContents("Tasma 2");
        t3.printContents("Tasma 3");
        cout << "\n";
    }
};

void loadRandom(Tape& tape) {
    int count;
    cout << "Podaj liczbe rekordow: ";
    cin >> count;

    tape.beginWriting();
    for (int i = 0; i < count; i++) {
        Record r;
        r.a = REC_MIN_VAL + rand() % REC_MAX_VAL;
        r.b = REC_MIN_VAL + rand() % REC_MAX_VAL;
        r.c = REC_MIN_VAL + rand() % REC_MAX_VAL;
        tape.writeRecord(r);
    }
    tape.finishWriting();
}

void loadManual(Tape& tape) {
    int count;
    cout << "Podaj liczbe rekordow: ";
    cin >> count;

    tape.beginWriting();
    for (int i = 0; i < count; i++) {
        Record r;
        cout << "Rekord " << (i + 1) << " (a b c): ";
        cin >> r.a >> r.b >> r.c;
        tape.writeRecord(r);
    }
    tape.finishWriting();
}

void loadText(Tape& tape) {
    string filename;
    cout << "Podaj nazwe pliku: ";
    cin >> filename;

    ifstream file(filename.c_str());
    if (!file) {
        cout << "Nie udalo sie otworzyc pliku!\n";
        return;
    }

    tape.beginWriting();
    Record r;
    while (file >> r.a >> r.b >> r.c) {
        tape.writeRecord(r);
    }
    tape.finishWriting();
}

int main() {
    srand(time(NULL));

    cout << "Sortowanie naturalne zewnetrzne (Wariant 51 - NWW)\n";
    cout << "1. Generuj losowe rekordy\n";
    cout << "2. Wprowadz rekordy recznie\n";
    cout << "3. Wczytaj rekordy z pliku tekstowego\n";
    cout << "Wybor: ";
    int choice;
    cin >> choice;

    Tape t1("tasma1.bin");
    Tape t2("tasma2.bin");
    Tape t3("tasma3.bin");

    if (choice == 1)
        loadRandom(t1);
    else if (choice == 2)
        loadManual(t1);
    else if (choice == 3)
        loadText(t1);

    cout << "Tryb krokowy? (1 - tak, 0 - nie): ";
    int step;
    cin >> step;

    cout << "\nZawartosc poczatkowa:\n";
    t1.printContents("Tasma 1");

    NaturalMergeSort sorter(t1, t2, t3, step == 1);
    // nie wlicza zapisow i odczytow dyskowych wynikajacych z losowania danych
    t1.resetCounters();
    t2.resetCounters();
    t3.resetCounters();
    int phases = sorter.sort();

    cout << "\nZawartosc posortowana:\n";
    t1.printContents("Tasma 1");

    int totalReads = t1.diskReads + t2.diskReads + t3.diskReads;
    int totalWrites = t1.diskWrites + t2.diskWrites + t3.diskWrites;

    cout << "\nStatystyki:\n";
    cout << "Liczba faz: " << phases << "\n";
    cout << "Odczyty blokowe: " << totalReads << "\n";
    cout << "Zapisy blokowe: " << totalWrites << "\n";

    return 0;
}
