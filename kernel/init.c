// external headers
#include	"../limine/limine.h"

#include	"config.h"
#include	"console.h"

#include	"data.c"

#include	"console.c"

void kernel_init( void ) {
	// no information about graphics card cache?
	if( ! limine_framebuffer_request.response ) while( 1 ); // Houston, we have a problem...

	// preserve important information about framebuffer
	kernel_framebuffer_base_address_pixel	= (uint32_t *) limine_framebuffer_request.response -> framebuffers[ 0 ] -> address;
	kernel_framebuffer_width_pixel			= limine_framebuffer_request.response -> framebuffers[ 0 ] -> width;
	kernel_framebuffer_height_pixel			= limine_framebuffer_request.response -> framebuffers[ 0 ] -> height;
	kernel_framebuffer_pitch_byte			= limine_framebuffer_request.response -> framebuffers[ 0 ] -> pitch;

	// dimension of virtual console
	kernel_console_width_char	= kernel_framebuffer_width_pixel / KERNEL_CONSOLE_FONT_WIDTH_pixel;
	kernel_console_height_char	= kernel_framebuffer_height_pixel / KERNEL_CONSOLE_FONT_HEIGHT_pixel;

	// test
	kprintf( "Binary: %b\nDecimal: %u\nPointer: %p of kprintf.", 186, 0x10, &kernel_console_print );

	while( 1 );
}
