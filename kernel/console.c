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

	// move right
	kernel_console_cursor_x++;

	// check location
	kernel_console_cursor();
}

void kernel_console_cursor( void ) {
	// cursor inside console area?
	if( kernel_console_cursor_x >= kernel_console_width_char ) {
		// no, move to next line
		kernel_console_cursor_x = 0;
		kernel_console_cursor_y++;
	}

	// cursor inside console area?
	if( kernel_console_cursor_y < kernel_console_height_char ) return;

	// correction
	kernel_console_cursor_y = kernel_console_height_char - 1;

	// line 0
	uint8_t *target = (uint8_t *) kernel_framebuffer_base_address_pixel;
	// line 1
	uint8_t *source = (uint8_t *) ((uintptr_t) kernel_framebuffer_base_address_pixel + (KERNEL_CONSOLE_FONT_HEIGHT_pixel * kernel_framebuffer_pitch_byte));

	// size of `kernel_console_height_char` in Bytes
	uint64_t size_byte = kernel_framebuffer_pitch_byte * (kernel_console_height_char - 1) * KERNEL_CONSOLE_FONT_HEIGHT_pixel;

	// copy
	for( uint64_t i = 0; i < size_byte; i++ ) *target++ = *source++;

	// clean'up
	for( uint64_t i = 0; i < (kernel_framebuffer_pitch_byte * KERNEL_CONSOLE_FONT_HEIGHT_pixel); i++ ) *target++ = kernel_console_color_background;
}

void kernel_console_print( const char *string, ... ) {
	// properties of argument list
	__builtin_va_list argv;

	// start of argument list
	__builtin_va_start( argv, string );

	// parse string
	while( *string ) {
		// character
		uint8_t character = (uint8_t) *string++;

		// select behavior
		switch( character ) {
			// return (carriage return)
			case '\r': {
				// move cursor at beggining of line
				kernel_console_cursor_x = 0;

				// next
				continue;
			}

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

		}

		// we cannot recognize any sequence or special character

		// show it
		kernel_console_char( character );
	}

	// end of arguemnt list
	__builtin_va_end( argv );
}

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
