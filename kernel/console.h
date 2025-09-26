#define	KERNEL_CONSOLE_FONT_WIDTH_pixel		8
#define	KERNEL_CONSOLE_FONT_HEIGHT_pixel	16

void kernel_console_char( uint8_t character );
void kernel_console_cursor( void );
void kernel_console_print( const char *string, ... );
void kernel_console_value( uint64_t value, uint8_t base );