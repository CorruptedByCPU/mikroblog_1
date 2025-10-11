Powrót do tematu na forum > [Programowanie systemowe procesorów z rodziny x86-64](https://4programmers.net/Forum/Hardware_Software/376880-programowanie_systemowe_procesorow_z_rodziny_x86_64).

# Menu

1. [Środowisko produkcyjne.](https://4programmers.net/Mikroblogi/View/147178)
2. Framebuffer, czcionka, konsola oraz kprintf.

---
---

W tym wpisie prześledzimy krok po kroku implementację prostej konsoli.

# Framebuffer

Po uruchomieniu naszej płyty ISO i wybraniu jedynego dostępnego wpisu (**4programmers**) w programie rozruchowym, otrzymujemy czysty czarny ekran. Procesor BSP pracuje w nieskończonej pętli nie oczekując od nas niczego.

W pierwszym kroku poprosimy program rozruchowy **Limine** o wszelkie informacje na temat dostępnej przestrzeni bufora pamięci karty graficznej (**framebuffer**). Jeśli nie wybraliśmy konkretnej rozdzielczości w pliku konfiguracyjnym `tools/limine.conf` to Limine, wybierze natywną dla naszego monitora.

<sub>Plik: `kernel/init.c`</sub>
```c
// external header
#include	"../limine/limine.h"
```

<sub>Plik: `kernel/data.c`</sub>
```c
struct limine_framebuffer_request limine_framebuffer_request = {
	.id			= LIMINE_FRAMEBUFFER_REQUEST,
	.revision	= 0,
	.response	= 0
};
```

W nagłówku znajdują się wszelkie definicje i struktury z których my jako system operacyjny możemy skorzystać. Na pierwszy ogień poprosiliśmy o właściwości dostępnego framebuffera. Jeśli nie otrzymaliśmy odpowiedzi, naszym oczom na zawsze pozostanie czarny ekran. <sup>Przynajmniej do najbliższego restartu ;)</sup>

<sub>Plik: `kernel/init.c`, funkcja: `kernel_init`</sub>
```c
// no information about graphics card cache?
if( ! limine_framebuffer_request.response ) while( 1 ); // Ciemność, widzę ciemność, ciemność widzę...
```

W rzeczywistości, nigdy nie spotkałem się z powyższą sytuacją, jak i ilość dostępnych buforów nigdy nie przekraczała wartości **1**.

W naszym systemie operacyjnym będziemy korzystać z bufora obsługującego 32 bity na piksel. <sup>(bpp - bits per pixel)</sup>

> 0x**XXRRGGBB**, XX - zarezerwowany, RR - czerwony, GG - zielony, BB - niebieski

Choć ostatni bajt (XX) nie jest używany przez bufor przestrzeni karty graficznej <sup>(zawsze ustawiamy wartość 0x00)</sup> to przyda się przy przechowywaniu wartości kanału alfa w późniejszym czasie.

Wskaźnik do odpowiedzi przechowywany w `limine_framebuffer_request.response`, którego struktura wygląda następująco: <sup>(źródło: https://codeberg.org/Limine/limine-protocol/src/branch/trunk/PROTOCOL.md#framebuffer-feature)</sup>

```c
struct limine_framebuffer_response {
    uint64_t revision;
    uint64_t framebuffer_count;
    struct limine_framebuffer **framebuffers;
};

struct limine_framebuffer {
    void		*address;
    uint64_t	width;
    uint64_t	height;
    uint64_t	pitch;
    uint16_t	bpp;
    uint8_t		memory_model;
    uint8_t		red_mask_size;
    uint8_t		red_mask_shift;
    uint8_t		green_mask_size;
    uint8_t		green_mask_shift;
    uint8_t		blue_mask_size;
    uint8_t		blue_mask_shift;
    uint8_t		unused[7];
    uint64_t	edid_size;
    void		*edid;

    /* response revision 1 */
    uint64_t	mode_count;
    struct		limine_video_mode **modes;
};
```

Najbardziej istotną informacją jest **pitch**, ściśle ujmując jest to szerokość linii w bajtach. Dlaczego w bajtach, a nie pikselach? Przy niestandardowych rozdzielczościach karta graficzna potrzebuje zoptymalizować swoją przestrzeń bufora dla lepszego zarządzania. Moż się okazać, że za ostatnim pikselem w linii jest jeszcze **pół** piksela lub więcej. Nie jest to przestrzeń odwzorowana na ekranie monitora. Zatem obliczenie pozycji pierwszego piksela dla jakiejkolwiek linii wykonujemy za pomocą:

```c
uint32_t *pixel = (uint32_t *) (y * pitch_in_bytes);
```

Wiedząc to wszystko możemy wylać trochę farby na ekran, zmieńmy kolor na zielony.

<sub>Przykład: `kernel/init.c`</sub>
```c
void kernel_init( void ) {
	void *base_address	= limine_framebuffer_request.response -> framebuffers[ 0 ] -> address;
	uint64_t width		= limine_framebuffer_request.response -> framebuffers[ 0 ] -> width;
	uint64_t height		= limine_framebuffer_request.response -> framebuffers[ 0 ] -> height;
	uint64_t pitch		= limine_framebuffer_request.response -> framebuffers[ 0 ] -> pitch;

	for( uint64_t y = 0; y < height; y++ ) {
		for( uint64_t x = 0; x < width; x++ ) {
			uint32_t *pixel = (uint32_t *) ((uintptr_t) base_address + (y * pitch));

			pixel[ x ] = 0x0000A538;
		}
	}

	while( 1 );
}
```

![4p-framebuffer](https://blackdev.org/shot/4p-framebuffer.png)

---

Wszystkie informacje udostępniane przez program rozruchowy Limine, zostaną utracone w niedalekiej przyszłości (dane zostaną zwolnione na rzecz systemu). Zapiszmy część istotnych informacji w zmiennych globalnych jądra systemu.

<sub>Plik: `kernel/data.c`</sub>
```c
uint32_t *kernel_framebuffer_base_address_pixel;
uint16_t kernel_framebuffer_width_pixel;
uint16_t kernel_framebuffer_height_pixel;
uint32_t kernel_framebuffer_pitch_byte;
```

<sub>Plik: `kernel/init.c`, funkcja: `kernel_init`</sub>
```c
// preserve important information about framebuffer
kernel_framebuffer_base_address_pixel	= (uint32_t *) limine_framebuffer_request.response -> framebuffers[ 0 ] -> address;
kernel_framebuffer_width_pixel			= limine_framebuffer_request.response -> framebuffers[ 0 ] -> width;
kernel_framebuffer_height_pixel			= limine_framebuffer_request.response -> framebuffers[ 0 ] -> height;
kernel_framebuffer_pitch_byte			= limine_framebuffer_request.response -> framebuffers[ 0 ] -> pitch;
```

# Czcionka

Istnieje wiele formatów czcionek tj. **TrueType Font**, **PC Screen Font** (którego używa np. Linux), **Scalable Vector Graphics** (tak, w tym też można trzymać czcionkę), **OpenType Font**, **Web Open Font Format** itp.

W naszym przypadku będziemy korzystać z **Bitmap Font**. Jest to format bardzo prosty jak i ściśle ograniczony względem poprzednich poprzez brak hinting (dopasowywanie do siatki pikseli) lub antialiasing (wygładzanie krawędzi). Posiada natomiast niezaprzeczalną zaletę, szybkość renderowania oraz brak potrzeby skalowania, co dla jądra systemu jest kluczowe.

*Bitmap Font* posiada wspólny z góry zdefiniowany rozmiar dla każdego znaku. Dla przykładu znak litery 'A' o formacie 8 na 16 pikseli. Szerokość 8 pikseli pozwoli nam zachować całą linię w jednym bajcie.

```c
Bity      Wartość  /--------\
00000000  0x00     |        |
00000000  0x00     |        |
00000000  0x00     |        |
00111100  0x3C     |  ####  |
01000010  0x42     | #    # |
01000010  0x42     | #    # |
01000010  0x42     | #    # |
01111110  0x7E ->  | ###### |
01000010  0x42     | #    # |
01000010  0x42     | #    # |
01000010  0x42     | #    # |
01000010  0x42     | #    # |
01000010  0x42     | #    # |
00000000  0x00     |        |
00000000  0x00     |        |
00000000  0x00     |        |
                   \--------/

uint8_t litera_A[ 16 ] = { 0x00, 0x00, 0x00, 0x3C, 0x42, 0x42, 0x42, 0x7E, 0x42, 0x42, 0x42, 0x42, 0x42, 0x00, 0x00, 0x00 };
```

Jest wiele narzędzi do tworzenia czcionek w formacie **Bitmap Font**, <sup>(np. Notatnik)</sup> ale nieodzownym w tamtym czasie był dla mnie poniższy. Udostępniony jeszcze na kanale **#osdevpl** <sup>(lub #osdev.pl - tak czy inaczej, obydwa nie żyją)</sup> serwisu IRC https://irc.freenode.net/. <sup>(pozdrawiam: milyges, mangado, devport)</sup>

![4p-font](https://blackdev.org/shot/4p-font.png)

Poniżej zamieszczam pełny kod powyższej czcionki obcięty do najbardziej istotnych dla nas znaków z tablicy ASCII, czyli od znaku spacji (0x20) do znaku Tyldy (0x7E).

<sub>Plik: `kernel/data.c`</sub>
```c
uint8_t kernel_console_font_matrix[] = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,	// " " Spacja
	0x00, 0x00, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x00, 0x10, 0x10, 0x00, 0x00, 0x00, 0x00,	// !
	0x00, 0x24, 0x24, 0x24, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,	// "
	0x00, 0x00, 0x24, 0x24, 0x24, 0x7E, 0x24, 0x24, 0x7E, 0x24, 0x24, 0x24, 0x00, 0x00, 0x00, 0x00,	// #
	0x00, 0x10, 0x10, 0x7C, 0x92, 0x90, 0x90, 0x7C, 0x12, 0x12, 0x92, 0x7C, 0x10, 0x10, 0x00, 0x00,	// $
	0x00, 0x00, 0x64, 0x94, 0x68, 0x08, 0x10, 0x10, 0x20, 0x2C, 0x52, 0x4C, 0x00, 0x00, 0x00, 0x00,	// %
	0x00, 0x00, 0x18, 0x24, 0x24, 0x18, 0x30, 0x4A, 0x44, 0x44, 0x44, 0x3A, 0x00, 0x00, 0x00, 0x00,	// &
	0x00, 0x10, 0x10, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,	// '

	// żartowałem ;) całość dostępna w repozytorium (link na końcu wpisu)
	// za dużo przewijania...
};
```

# Pikseloza

Znamy właściwości `framebuffera` oraz przygotowaliśmy czcionkę w formacie bitmapy. Stworzymy funkcję do wyświetlania pojedyńczego znaku na aktualnych współrzędnych kursora. Niezbędne będą nam dodatkowe informacje:

- szerokość i wysokość pojedynczego znaku,
- pozycja kursora na osi X oraz Y,
- kolor znaków i tła.

<sub>Plik: `kernel/console.h`</sub>
```c
#define	KERNEL_CONSOLE_FONT_WIDTH_pixel		8
#define	KERNEL_CONSOLE_FONT_HEIGHT_pixel	16
```

<sub>Plik: `kernel/data.c`</sub>
```c
uint16_t kernel_console_cursor_x			= 0;
uint16_t kernel_console_cursor_y			= 0;
uint32_t kernel_console_color_background	= 0x00000000;	// black
uint32_t kernel_console_color_foreground	= 0x00FFFFFF;	// white
```

Nazwy zmiennych i stałych staram się zawsze zapisywać jako pełne wyrażenia. Tak, mogą one być nieco za długie gdy są wplecione w kod, ale jak kto woli.

<sub>Plik: `kernel/console.c`</sub>
```c
void kernel_console_char( uint8_t character ) {
	// where is the beginning of character matrix?
	uint8_t *matrix = (uint8_t *) &kernel_console_font_matrix[ character * KERNEL_CONSOLE_FONT_HEIGHT_pixel ];

	// absolute address of first pixel (under cursor location)
	uint32_t *base_address = (uint32_t *) ((uintptr_t) kernel_framebuffer_base_address_pixel + (kernel_console_cursor_y * KERNEL_CONSOLE_FONT_HEIGHT_pixel * kernel_framebuffer_pitch_byte)) + (kernel_console_cursor_x * KERNEL_CONSOLE_FONT_WIDTH_pixel);

	// set pixels according to matrix of character
	for( uint8_t y = 0; y < KERNEL_CONSOLE_FONT_HEIGHT_pixel; y++ )
		for( uint8_t x = 0; x < KERNEL_CONSOLE_FONT_WIDTH_pixel; x++ ) {
			// current line of pixels
			uint32_t *pixel = (uint32_t *) ((uintptr_t) base_address + (y * kernel_framebuffer_pitch_byte));

			// set color of pixel
			if( matrix[ y ] & (1 << ((KERNEL_CONSOLE_FONT_WIDTH_pixel - 1) - x)) ) pixel[ x ] = kernel_console_color_foreground;
			else pixel[ x ] = kernel_console_color_background;
		}
}
```

Dla lepszej czytelności kodu, część wskaźników wyciągam "przed nawias". Pierwszy wskaźnik kieruje nas do początku konkretnedo znaku w tablicy macierzy, drugi wskazuje pierwszy piksel (**0**..7,**0**..15) w przestrzeni bufora karty graficznej dla aktualnej pozycji kursora.

Macierz znaku przetwarzamy linia po linii, nalezy pamiętać o odwróconej kolejności bitów.

```
7 6 5 4 3 2 1 0
0 0 0 0 0 0 0 0

pixel nr 0 to 7 bit
```

Wywołując teraz funkcję `kernel_console_char( 'A' );` otrzymamy "wydrukowany" znak litery **A** w górnym lewym rogu ekranu.

![4p-a](https://blackdev.org/shot/4p-a.png)

Pierwsze koty za płoty.

# Konsola

Niezależnie ile razy wykonamy funkcję `kernel_console_char(' )` znak zawsze będzie wyświetlony w tym samym miejscu zastępując poprzedni. Powinniśmy przesuwać nasz niewidzialny kursor o jedną pozycję w prawo po każdym wydrukowanym znaku.

W tym celu niezbędne będą nam dodatkowe zmienne zainicjowane przed użyciem funkcji `kernel_console_char`:

- szerokość przestrzeni wirtualnej konsoli <sup>w znakach</sup>
- wysokość przestrzeni wirtualnej konsoli <sup>też w znakach</sup>

<sub>Plik: `kernel/data.c`</sub>
```c
uint16_t kernel_console_width_char;
uint16_t kernel_console_height_char;
```

<sub>Plik: `kernel/init.c`, funkcja: `kernel_init`</sub>
```c
// dimension of virtual console
kernel_console_width_char	= kernel_framebuffer_width_pixel / KERNEL_CONSOLE_FONT_WIDTH_pixel;
kernel_console_height_char	= kernel_framebuffer_height_pixel / KERNEL_CONSOLE_FONT_HEIGHT_pixel;
```

Natomiast zaraz po wyjściu z pętli przetwarzającej piksele dla znaku, dodamy  modyfikację pozycji kursora oraz wywołanie funkcji obsługującej wyjątki z nim związane:

<sub>Plik: `kernel/console.c`, funkcja: `kernel_console_char`</sub>
```c
// move cursor right
kernel_console_cursor_x++;

// check location
kernel_console_cursor();
```

<sub>Plik: `kernel/console.c`</sub>
```c
void kernel_console_cursor( void ) {
	// cursor inside console area?
	if( kernel_console_cursor_x >= kernel_console_width_char ) {
		// no, move to next line
		kernel_console_cursor_x = 0;
		kernel_console_cursor_y++;
	}
}
```

Zmieniając teraz pojedyncze wywołanie funkcji na mały zestaw:

<sub>Plik: `kernel/init.c` > `kernel_init</sub>
```c
kernel_console_color_foreground = 0x00000000;
kernel_console_color_background = 0x0000FF00;
kernel_console_char( '4' );

kernel_console_color_foreground = 0x00FFFFFF;
kernel_console_color_background = 0x00000000;
kernel_console_char( 'p' );

kernel_console_color_foreground = 0x00EEEEEE;
kernel_console_char( 'r' );

kernel_console_color_foreground = 0x00DDDDDD;
kernel_console_char( 'o' );

kernel_console_color_foreground = 0x00CCCCCC;
kernel_console_char( 'g' );

kernel_console_color_foreground = 0x00BBBBBB;
kernel_console_char( 'r' );

kernel_console_color_foreground = 0x00AAAAAA;
kernel_console_char( 'a' );

kernel_console_color_foreground = 0x00999999;
kernel_console_char( 'm' );

kernel_console_color_foreground = 0x00888888;
kernel_console_char( 'm' );

kernel_console_color_foreground = 0x00777777;
kernel_console_char( 'e' );

kernel_console_color_foreground = 0x00666666;
kernel_console_char( 'r' );

kernel_console_color_foreground = 0x00555555;
kernel_console_char( 's' );

kernel_console_color_foreground = 0x00FFFFFF;
kernel_console_char( '!' );
```

Otrzymamy taki oto efekt :)

![4p](https://blackdev.org/shot/4p.png)

<hr />

Wyświetlanie znaku za znakiem w powyższy sposób jest mało optymalne, nieprawdaż? Czas na ciągi (tzw. **string**).

```c
uint8_t lorem_ipsum[] = "Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat.";

for( uint64_t i = 0; i < sizeof( lorem_ipsum ); i++ ) {
	// show character
	kernel_console_char( lorem_ipsum[ i ] );

	// change color towards to green
	kernel_console_color_foreground -= 0x00010001;
}
```

Powyższy kod po uruchomieniu spowoduje wyjątek procesora i restart wirtualnej maszyny... Wydawać by się mogło, że nie ma w niej nic nadzwyczajnego, ale szczegół tkwi w kompilatorze i jego zarządzaniu stosem. Clang jak i GCC, na dzień dobry posiadają włączony mechanizm ochrony stosu (eng. stack protector) - do funkcji wstawiany jest dodatkowy fragment tzw. kanarek (stack canary). Jego głównym zadaniem jest ochrona przed atakami typu **buffer overflow**. To jeden z podstawowych mechanizmów bezpieczeństwa we współczesnych systemach (obok ASLR, NX bit itd.).

W jądrze systemu operacyjnego ten mechanizm często przeszkadza, gdyż:

- wymaga biblioteki wspierającej - do obsługi błędu **stack protectora** potrzebna jest funkcja `__stack_chk_fail()`, którą kompilator automatycznie woła, a nasz system operacyjny jej nie powiada,
- nadmiarowy kod – w niskopoziomowym środowisku (czyli u nas) chcesz pełnej kontroli nad tym, co ląduje w pliku wynikowym. Stack protector generuje dodatkowe instrukcje, których nie potrzebujemy,
- własny mechanizm bezpieczeństwa – w jądrach zwykle implementuje się własne techniki zabezpieczeń, zamiast polegać na tym, co generuje kompilator.

Zatem w jaki sposób pozbyć się uciążliwego mechanizmu? Do flag kompilatora dodajemy jeszcze jedną **-fno-stack-protector**.

<sub>Plik: `make.sh`</sub>
```sh
${C} -c kernel/init.c -o build/init.o -march=x86-64 -mtune=generic -ffreestanding -fno-stack-protector
```

Dodatkowo, jeśli korzystasz z kompilatora Clang to nie posiada on wbudowanych funkcji do obsługi ciągów danych: `memcpy`, `memset`, `memmove` oraz `memcmp` przez co jest uzależniony od standardowej biblioteki C. Aby można było skompilować jądro systemu, potrzebujemy dodać następującą funkcję przed inicjalizacją jądra.

<sub>Plik: `kernel/init.c`</sub>
```c
void memcpy( uint8_t *target, uint8_t *source, uint64_t length ) { for( uint64_t i = 0; i < length; i++) target[ i ] = source[ i ]; }
```

Po wygenerowaniu nowego obrazu płyty ISO naszym oczom ukaże się następujący ekran:

![4p-string](https://blackdev.org/shot/4p-string.png)

<hr />

Ilość tekstu na konsoli na pewno będzie większa niż pozwala nam na to przestrzeń ekranu. Potrzebujemy "przesunąć" wszystkie wyświetlone linie tekstu o jedną pozycję w górę, gdy nastąpi przesunięcie kursora poza granicę konsoli (oś Y). Wpierw obsługa kursora na osi Y:

<sub>Plik: `kernel/console.c`, funkcja `kernel_console_cursor`</sub>
```c
// cursor inside console area?
if( kernel_console_cursor_y < kernel_console_height_char ) return;

// correction
kernel_console_cursor_y = kernel_console_height_char - 1;
```

Następnie określmy które piksele skopiujemy o jedną linię wstecz.

<sub>Plik: `kernel/console.c`, funkcja `kernel_console_cursor`</sub>
```c
// linia 0
uint8_t *target = (uint8_t *) kernel_framebuffer_base_address_pixel;
// linia 1
uint8_t *source = (uint8_t *) ((uintptr_t) kernel_framebuffer_base_address_pixel + (KERNEL_CONSOLE_FONT_HEIGHT_pixel * kernel_framebuffer_pitch_byte));
```

Ilość linii do skopiowania (zawsze o jedną mniej, pierwsza poprostu znika).

<sub>Plik: `kernel/console.c`, funkcja `kernel_console_cursor`</sub>
```c
// size of `kernel_console_height_char` in Bytes
uint64_t size_byte = kernel_framebuffer_pitch_byte * (kernel_console_height_char - 1) * KERNEL_CONSOLE_FONT_HEIGHT_pixel;
```

Kopiujemy bajt po bajcie (najwolniejszy sposób). Pamiętaj, ilość pikseli <sup>(pixel * 32bpp)</sup> nie musi być równa ilości bajtów na linię. Choć często się pojawia, jeśli weźmiemy po wzgląd tylko rozdzielczości typu np. **HD**.

<sub>Plik: `kernel/console.c`, funkcja `kernel_console_cursor`</sub>
```c
// copy
for( uint64_t i = 0; i < size_byte; i++ ) *target++ = *source++;
```

Ostatnia czynność do wykonania to wyczyszczenie (wypełnienie kolorem tła) ostatniej linii, na ten moment zawiera tylko śmieci.

<sub>Plik: `kernel/console.c`, funkcja `kernel_console_cursor`</sub>
```c
// clean'up
for( uint64_t i = 0; i < (kernel_framebuffer_pitch_byte * KERNEL_CONSOLE_FONT_HEIGHT_pixel); i++ ) *target++ = kernel_console_color_background;
```

Efekt przewijania zawartości konsoli zaprezentuję za pomocą prostej pętli.

```c
while( 1 ) for( uint64_t i = 0; i < sizeof( lorem_ipsum ); i++ ) kernel_console_char( lorem_ipsum[ i ] );
```

![4p-scroll](<https://blackdev.org/shot/4p-scroll.gif>)

# kprintf

W niedługim czasie będziemy chcieli wyświetlić dodatkowe informacje tj. liczby różnego formatu, obsłużyć znaki specjalne (np. NEW_LINE, RETURN), zmienić kolorystykę, przesuniąć wirtualny kursor (tak, do sprzętowego kursora nie mamy jeszcze dostępu) na inną pozycję czy zmodyfikować przestrzeń konsoli.

Przykład:
```c
// wyświetl wartość 512 w miejscu "%u"
"Available %u KiB of memory.\nReady.", 512

// wyświetl "Hello!" w kolorze zielonym
"\e[32mHello!"

// przesuń kursor o jedną pozycję w górę
"\e[A"

// wyczyść całą aktualną linię, pozycja kursora nie podlega zmianie
"\e[2K"
```

Tylko część sekwencji <sup>(gdyż takim mianem je nazywamy)</sup> zostanie zaimplementowana, te najbardziej dla nas istotne na ten moment.

**Podstawowe** <sup>(normalne znaki sterujące typu ASCII, nie są częścią sekwencji)</sup>
|||
|-|-|
|**\n**|przesuń kursor do nowej linii|
|**\r**|przesuń kursor na początek aktualnej linii|
|

**Zmienne/Stałe**

|||
|-|-|
|**%c**|Wyświetl pojedyńczy znak. <sup>(argument typu uint8_t)</sup>|
|**%u**|Wyświetl wartość w formacie decymalnej bez znaku. <sup>(unsigned)</sup>|
|**%p**|Wyświetl wartość w postaci wskaźnika.|
|

Oczywiście istnieje tego o wiele więcej, można się zapoznać na stronie [ANSI Escape Code](https://en.wikipedia.org/wiki/ANSI_escape_code).

Aby nasza funkcja mogła przyjmować zarówno format string, jak i zmienną liczbę argumentów, musimy użyć specjalnych makr kompilatora do obsługi takiej składni...

Chodzi o to, że w C nie możemy „ręcznie” dostać się do argumentów zmiennej liczby parametrów. Standard języka tego zabrania i pozostawia sposób ich przekazywania w gestii ABI (ang. Application Binary Interface) danego kompilatora/architektury.

Argumenty funkcji wcale nie muszą leżeć kolejno na stosie. W wielu ABI część argumentów trafia do rejestrów, część na stos, a sposób ich zapisu zależy od:

- architektury (x86, x86_64, ARM, RISC-V, …),
- kompilatora (GCC, Clang, MSVC…),
- opcji kompilacji, optymalizacji.

Gdybyśmy spróbowali „na siłę” przesuwać wskaźnik po stosie, to:

- na jednej platformie mogłoby działać,
- na innej skończy się błędem (bo argumenty są w rejestrach, a nie na stosie).

Podstawowy szkielet funkcji **kprintf**, obsługującej format string i zmienną liczbę argumentów, wygląda tak:

<sub>Plik: `kernel/console.c`</sub>
```c
void kernel_console_print( const char *string, ... ) {
	// properties of argument list
	__builtin_va_list argv;

	// start of argument list
	__builtin_va_start( argv, string );

	// parse string
	// [...]

	// end of argument list
	__builtin_va_end( argv );
}
```

Obsługa "karetki" jest najprostrza ze wszystkich, dlatego idzie na pierwszy ogień jako przykład obsługi logiki:

<sub>Plik: `kernel/console.c`, funkcja `kernel_console_print`</sub>
```c
// parse string
while( *string ) {
	// character
	uint8_t character = (uint8_t) *string++;

	// select behavior
	switch( character ) {
		// return (carriage return)
		case '\r': {
			// move cursor at beginning of line
			kernel_console_cursor_x = 0;

			// check boundary
			kernel_console_cursor();

			// next
			continue;
		}
	}

	// we cannot recognize any sequence or special character

	// show it
	kernel_console_char( character );
}
```

Następnym prostym znakiem do obsługi jest przesunięcie do nowej linii:

<sub>Plik: `kernel/console.c`, funkcja `kernel_console_print`</sub>
```c
// next line
case '\n': {
	// move cursor at beginning of next line
	kernel_console_cursor_x = 0;
	kernel_console_cursor_y++;

	// check boundary
	kernel_console_cursor();

	// next
	continue;
}
```

Nasz pierwszy przykładowy ciąg znaków jest już po części poprawnie przetwarzany. Słowo `Ready.` znajdzie się w nowej linii.

```c
// test
kernel_console_print( "Available %u KiB of memory.\nReady.", 512 );
```

![4p-new-line](https://blackdev.org/shot/4p-new-line.png)

Zanim przejdziemy do obsługi wyświetlania sekwencji wartości, musimy przygotować samą funkcję przetwarzającą wartości. Dodamy w niej obsługę paru podstaw liczbowych tj. wartości binarne, dziesiętne i heksadecymalne.

<sub>Plik: `kernel/console.c`</sub>
```c
void kernel_console_value( uint64_t value, uint8_t base ) {
	// we do not support all bases
	if( base != STD_BASE_NUMBER_BINARY && base != STD_BASE_NUMBER_DECIMAL && base != STD_BASE_NUMBER_HEXADECIMAL ) return;	// ignore

	// prepare cache for maximum possible amount of digits
	uint8_t digits[ 64 ] = { STD_ASCII_DIGIT_0 };

	// next digit offset
	uint8_t d = 0;

	// convert value to individual digits
	while( value ) {
		// first digit of the value
		uint8_t digit = value % base;

		// convert digit to ASCII

		// for decimal format
		if( digit < STD_BASE_NUMBER_DECIMAL ) digits[ d++ ] = digit + STD_ASCII_DIGIT_0;

		// or hexadecimal
		else digits[ d++ ] = digit + 0x37;

		// truncate a digit from value
		value /= base;
	};

	// show at least ZERO
	if( ! d ) d++;

	// display generated digits from value
	while( d ) kernel_console_char( digits[ --d ] );
}
```

Wytłumaczenia wymaga linia z wartością `0x37`, jeśli wyodrębniona cyfra jest większa od **9** to mamy do czynienia z liczbą hexadecymalną. Przyjmuję tutaj że litery z wartości heksadecymalnej wyświetlam literę z dużej.

Przykład:
```
wyodrębniona cyfra:
	0x0A + 0x37 = 0x41, 'A' a tablicy ASCII
	0x0B + 0x37 = 0x42, 'B'
	0x0C + 0x37 = 0x43, 'C'
	0x0D + 0x37 = 0x44, 'D'
	0x0E + 0x37 = 0x45, 'E'
	0x0F + 0x37 = 0x46, 'F'
```

Dodatkowo jak zapewne nie umkneło to waszym oczom, pojawiły się *magiczne* stałe, zamiast wartości liczbowych:

- STD_BASE_NUMBER_BINARY,
- STD_BASE_NUMBER_DECIMAL,
- STD_BASE_NUMBER_HEXADECIMAL,

i więcej w przyszłości...

To dobry moment by rozpocząć przygotowywanie standardowej biblioteki C. Będzie ona posiadała definicje, struktury oraz parę istotnych funkcji - które będą wykorzystywane w prawie każdym aspekcie naszego systemu operacyjnego począwszy od jądra systemu, po biblioteki czy programy. Poniżej przykładowy kod naszego nagłówka biblioteki standardowej C.

<sub>Plik: `library/std.h`</sub>
```c
#ifndef	STD
	#define	STD

	// This allows you to write code that is independent of the processor architecture (32-bit, 64-bit, etc.) and be certain about the size of variables.
	#include	"stdint.h"

	#define	STD_ASCII_NEW_LINE			0x0A
	#define	STD_ASCII_RETURN			0x0D
	#define	STD_ASCII_DIGIT_0			0x30

	#define	STD_BASE_NUMBER_BINARY		2
	#define	STD_BASE_NUMBER_DECIMAL		10
	#define	STD_BASE_NUMBER_HEXADECIMAL	16

	// only Clang requires functions below (as he doesn't have it), if using GCC - can be removed

	// copy memory content to different place
	void memcpy( uint8_t *target, uint8_t *source, uint64_t length ) { for( uint64_t i = 0; i < length; i++) target[ i ] = source[ i ]; }
	// set memory area with definied value
	void memset( uint8_t *cache, uint8_t value, uint64_t length ) { for( uint64_t i = 0; i < length; i++ ) cache[ i ] = value; }
#endif
```

Aby nie importować biblioteki na początku każdego projektu, zmienimy trochę plik bufujący system:

<sub>Plik: <sub>make.sh</sub>
```sh
# z
C="clang"

# na
C="clang -include ./library/std.h"
```

Mając przygotowaną funkcję przetwarzania wartości liczbowych, możemy dokończyć nasz `kprintf`.

<sub>Plik: `kernel/console.c`, funkcja `kernel_console_print`</sub>
```c
// insert
case '%': {
	// value type or character
	character = (uint8_t) *string++;

	// just show percent character
	if( character == '%' ) break;

	// select behavior
	switch( character ) {
		// binary value
		case 'b': {
			// show
			kernel_console_print( "0b" );
			kernel_console_value( __builtin_va_arg( argv, uint64_t ), STD_BASE_NUMBER_BINARY );

			// done
			continue;
		}

		// unsigned decimal value
		case 'u': {
			// show
			kernel_console_value( __builtin_va_arg( argv, uint64_t ), STD_BASE_NUMBER_DECIMAL );

			// done
			continue;
		}

		// pointer value
		case 'p': {
			// show
			kernel_console_print( "0x" );
			kernel_console_value( __builtin_va_arg( argv, uint64_t ), STD_BASE_NUMBER_HEXADECIMAL );

			// done
			continue;
		}

		// unrecognized
		default:
			kernel_console_char( STD_ASCII_PERCENT );
	}
}
```

Mamy już prostą konsole i będziemy mogli wyświetlać istotne informacje podczas dalszej inicjalizacji jądra systemu lub pojawiających się błędów.

Cały czas mówimy o `kprintf`, a nigdzie tej funkcji nie zaimplementowaliśmy... otóż istnieje i nazywa się `kernel_console_print`, a jej alias `kprintf` utworzymy następująco.

<sub>Plik: `kernel/config.h`</sub>
```c
#define	kprintf	kernel_console_print
```

<sub>Przykład: `kernel/init.c`, funkcja `kernel_init`</sub>

```c
// test
kprintf( "Binary: %b\nDecimal: %u\nPointer: %p of `kprintf`.", 186, 0x10, &kernel_console_print );
```

![4p-kprintf](https://blackdev.org/shot/4p-kprintf.png)

Repozytorium: https://github.com/CorruptedByCPU/mikroblog_1
