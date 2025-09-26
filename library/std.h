#ifndef	STD
	#define	STD

	// This allows as to write code that is independent of the processor architecture (32-bit, 64-bit, etc.) and be certain about the size of variables.
	#include	"stdint.h"

	#define	STD_ASCII_NEW_LINE			0x0A
	#define	STD_ASCII_RETURN			0x0D
	#define	STD_ASCII_DIGIT_0			0x30

	#define	STD_BASE_NUMBER_BINARY		2
	#define	STD_BASE_NUMBER_DECIMAL		10
	#define	STD_BASE_NUMBER_HEXADECIMAL	16

	// only Clang requires below two functions (as he doesn't have them), if using GCC - can be removed

	// copy memory content to different place
	void memcpy( uint8_t *target, uint8_t *source, uint64_t length ) { for( uint64_t i = 0; i < length; i++) target[ i ] = source[ i ]; }
	// set memory area with definied value
	void memset( uint8_t *cache, uint8_t value, uint64_t length ) { for( uint64_t i = 0; i < length; i++ ) cache[ i ] = value; }
#endif