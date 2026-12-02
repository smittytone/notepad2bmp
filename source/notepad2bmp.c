/*
    notepad2bmp

    Copyright © 2026 Tony Smith. All rights reserved.

    Version 0.5.0

    MIT License
    Permission is hereby granted, free of charge, to any person obtaining a copy
    of this software and associated documentation files (the "Software"), to deal
    in the Software without restriction, including without limitation the rights
    to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
    copies of the Software, and to permit persons to whom the Software is
    furnished to do so, subject to the following conditions:

    The above copyright notice and this permission notice shall be included in all
    copies or substantial portions of the Software.

    THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
    IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
    FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
    AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
    LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
    OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
    SOFTWARE.
*/

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <stdbool.h>
#include <getopt.h>
#include <unistd.h>


/*
    CONSTANTS
*/
#define RAW_DATA_SIZE                           4096
#define UNSCALED_WIDTH                          480
#define UNSCALED_HEIGHT                         64
#define UNSCALED_DATA_SIZE                      (UNSCALED_WIDTH * UNSCALED_HEIGHT)
#define SCALE_FACTOR                            3
#define SCALED_WIDTH                            (UNSCALED_WIDTH * SCALE_FACTOR)
#define SCALED_HEIGHT                           (UNSCALED_HEIGHT * SCALE_FACTOR)
#define SCALED_DATA_SIZE                        (SCALED_WIDTH * SCALED_HEIGHT)

#define BMP_V1_HEADER_DATA_SIZE                 62
#define BMP_V5_HEADER_DATA_SIZE                 146

#define BMP_HEADER_FILE_SIZE_INDEX              2
#define DIB_V5_HEADER_WIDTH_INDEX               4
#define DIB_V5_HEADER_HEIGHT_INDEX              8
#define DIB_V5_HEADER_BITS_PER_PIXEL_INDEX      14
#define DIB_V5_HEADER_DATA_SIZE_INDEX           20
#define DIB_V5_HEADER_H_RESOLUTION_INDEX        24
#define DIB_V5_HEADER_V_RESOLUTION_INDEX        28

#define ERROR_NONE                              0
#define ERROR_COULD_NOT_OPEN_SOURCE_FILE        1
#define ERROR_COULD_NOT_CLOSE_SOURCE_FILE       2
#define ERROR_FILE_OVERWRITE_DISALLOWED         3
#define ERROR_COULD_NOT_OPEN_OUTPUT_FILE        4
#define ERROR_COULD_NOT_WRITE_OUTPUT_FILE       5
#define ERROR_COULD_NOT_CLOSE_OUTPUT_FILE       6
#define ERROR_NOT_NC100_SCREENSHOT_FILE         7


/*
    STRUCTURES
 */
typedef struct {
    bool do_scale;
    bool do_lcd;
    bool do_force;
} Settings;


/*
    FORWARD DECLARATIONS
*/
int  output_header_bytes(const char* data, FILE *outfile, const unsigned int byteCount);
void scale(const char* source, char* destination);
int  convert(const char* inpath, const char* outpath, const Settings* settings);
int  fileExists(const char* path);
bool hasNC100Extension(const char* path);
void show_error(const int error_code, const char* info);
void show_help(void);


/*
    BMP HEADER DATA
    These are stock values for the size and type of file we are generating. They comprise:

    1. BMP general header
    2. Device-independent bitmap header (multiple versions included; version 5 used)
    3. Colour look-up table

    For more on the BMP format see https://en.wikipedia.org/wiki/BMP_file_format
*/
const char BMP_HEADER[14] = {
    0x42,0x4D,                  // TYPE (BM)
    0x92,0x0F,0x00,0x00,        // FILE SIZE (3840+14+124+8)
    0x00,0x00,0x00,0x00,        // RESERVED
    0x92,0x00,0x00,0x00         // Offset to the pixel data (14+124+8)
};

/*
const char DIB_V1_HEADER[40] = {
    0x28,0x00,0x00,0x00,        // HEADER SIZE (40 bytes)
    0xE0,0x01,0x00,0x00,        // IMAGE WIDTH (480)
    0x40,0x00,0x00,0x00,        // IMAGE HEIGHT (64)
    0x01,0x00,                  // COLOUR PLANES (1)
    0x01,0x00,                  // BITS PER PIXEL (1)
    0x00,0x00,0x00,0x00,        // COMPRESSION (0)
    0x00,0x10,0x00,0x00,        // DATA SIZE (4096)
    0x13,0x0B,0x00,0x00,        // HORIZONTAL RESOLUTION in DOTS PER METRE (calculated from 72dpi)
    0x13,0x0B,0x00,0x00,        // VERTICAL RESOLUTION in DOTS PER METRE (calculated from 72dpi)
    0x02,0x00,0x00,0x00,        // NO. COLOURS IN THE PALETTE
    0x00,0x00,0x00,0x00         // IMPORTANT COLOURS (0 = ALL)
};

const char DIB_V4_HEADER[108] = {
    0x6C,0x00,0x00,0x00,        // HEADER SIZE (108 bytes)
    0xE0,0x01,0x00,0x00,        // IMAGE WIDTH (480)
    0x40,0x00,0x00,0x00,        // IMAGE HEIGHT (64)
    0x01,0x00,                  // COLOUR PLANES (1)
    0x01,0x00,                  // BITS PER PIXEL (1)
    0x00,0x00,0x00,0x00,        // COMPRESSION (0)
    0x00,0x10,0x00,0x00,        // DATA SIZE (4096)
    0x13,0x0B,0x00,0x00,        // HORIZONTAL RESOLUTION in DOTS PER METRE (calculated from 72dpi)
    0x13,0x0B,0x00,0x00,        // VERTICAL RESOLUTION in DOTS PER METRE (calculated from 72dpi)
    0x02,0x00,0x00,0x00,        // NO. COLOURS IN THE PALETTE
    0x00,0x00,0x00,0x00,        // IMPORTANT COLOURS (0 = ALL)
    0x00,0x00,0x00,0x00,        // R MASK
    0x00,0x00,0x00,0x00,        // G MASK
    0x00,0x00,0x00,0x00,        // B MASK
    0x00,0x00,0x00,0x00,        // A MASK
    0x42,0x47,0x52,0x73,        // COLOUR SPACE TYPE (sRGB)
    0x00,0x00,0x00,0x00,        // ENDPOINTS
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,        // R GAMMA
    0x00,0x00,0x00,0x00,        // G GAMMA
    0x00,0x00,0x00,0x00,        // B GAMMA
};
*/

const char DIB_V5_HEADER[124] = {
    0x7C,0x00,0x00,0x00,        // HEADER SIZE (124 bytes)
    0xE0,0x01,0x00,0x00,        // IMAGE WIDTH (480)
    0x40,0x00,0x00,0x00,        // IMAGE HEIGHT (64)
    0x01,0x00,                  // COLOUR PLANES (1)
    0x01,0x00,                  // BITS PER PIXEL (1)
    0x00,0x00,0x00,0x00,        // COMPRESSION (0)
    0x00,0x0F,0x00,0x00,        // DATA SIZE (3840 = 64 rows x 60 bytes)
    0x13,0x0B,0x00,0x00,        // HORIZONTAL RESOLUTION in DOTS PER METRE (calculated from 72dpi)
    0x13,0x0B,0x00,0x00,        // VERTICAL RESOLUTION in DOTS PER METRE (calculated from 72dpi)
    0x02,0x00,0x00,0x00,        // NO. COLOURS IN THE PALETTE
    0x00,0x00,0x00,0x00,        // IMPORTANT COLOURS (0 = ALL)
    0x00,0x00,0x00,0x00,        // R MASK
    0x00,0x00,0x00,0x00,        // G MASK
    0x00,0x00,0x00,0x00,        // B MASK
    0x00,0x00,0x00,0x00,        // A MASK
    0x42,0x47,0x52,0x73,        // COLOUR SPACE TYPE (sRGB)
    0x00,0x00,0x00,0x00,        // ENDPOINTS
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,        // R GAMMA
    0x00,0x00,0x00,0x00,        // G GAMMA
    0x00,0x00,0x00,0x00,        // B GAMMA
    0x00,0x00,0x00,0x00,        // INTENT
    0x00,0x00,0x00,0x00,        // PROFILE DATA
    0x00,0x00,0x00,0x00,        // PROFILE SIZE
    0x00,0x00,0x00,0x00         // RESERVED
};

// This CLT contains two colours: white and black
const char BMP_CLT_WHITE[8] = {
    0xFF,0xFF,0xFF,0x00,        // WHITE IN BGRA
    0x00,0x00,0x00,0x00         // BLACK IN BGRA
};

// This CLT contains two colours: 'LCD Olive' and black
const char BMP_CLT_LCD[8] = {
    0x70,0x9D,0xA8,0x00,        // LCD GREEN IN BGRA
    0x00,0x00,0x00,0x00         // BLACK IN BGRA
};


/*
    MAIN ROUTINE
*/
int main (int argc, char *argv[] ) {

    // FROM 0.4.0
    // Replace many original vars
    char*       source_path = NULL;
    char*       target_path = NULL;
    int         option_index = 0;
    int         short_option = -1;
    bool        do_free_target_path = false;
    // Prevent error reporting by `getopt_long()`
                opterr = 0;
    // FROM 0.5.0
    Settings settings = {
        true, false, false
    };

    // Define long options
    static struct option long_options[] = {
        {"rawsize", no_argument, NULL, 'r'},
        {"lcd",     no_argument, NULL, 'l'},
        {"force",   no_argument, NULL, 'f'},
        {"help",    no_argument, NULL, 'h'},
        {0, 0, NULL, 0}
    };

    // Too few args? Print help
    if (argc < 2) {
        show_help();
        exit(0);
    }

    // Process args
    while (1) {
        short_option = getopt_long(argc, argv, "lfrh", long_options, &option_index);
        if (short_option == -1) break;
        switch(short_option) {
            case 'r':
                settings.do_scale = false;
            break;
            case 'l':
                settings.do_lcd = true;
            break;
            case 'f':
                settings.do_force = true;
            break;
            case 'h':
                show_help();
                exit(0);
            break;
            default:
                if (optopt != 0) {
                    fprintf(stderr, "[ERROR] Unknown option '-%c'\n", optopt);
                } else {
                    fprintf(stderr, "[ERROR] Unknown option '%s'\n", argv[optind - 1]);
                }
                exit(1);
        }
    }

    // Process positional args, ie. the file paths
    // TODO Update to handle multiple paths
    int arg_count = 0;
    if (optind < argc) {
        while (optind < argc) {
            if (arg_count == 0) {
                source_path = argv[optind++];
                arg_count++;
            } else if (arg_count == 1) {
                target_path = argv[optind++];
                if (optind < argc) {
                    // Further args, which will be ignored, so warn
                    fprintf(stderr, "[WARNING] Source and target paths specified -- ignoring other arguments\n");
                }
                break;
            }
        }
    } else {
        fprintf(stderr, "[ERROR] Missing path to source screenshot\n");
        exit(1);
    }

    // Check the target path
    if (target_path != NULL) {
        // FROM 0.3.0
        // Make sure the supplied destination file name ends in '.bmp'
        // (case-insensitively, so `shot.BMP` is not given a second extension)
        size_t target_len = strlen(target_path);
        if (target_len < 4 || strcasecmp(&target_path[target_len - 4], ".bmp") != 0) {
            // It does not end in '.bmp' so add it
            char* tmp_target_path = calloc(target_len + 5, sizeof(char));
            if (tmp_target_path == NULL) {
                fprintf(stderr, "[ERROR] Could not create buffer for converted file\n");
                exit(1);
            }
            do_free_target_path = true;
            strcpy(tmp_target_path, target_path);
            strcpy(&tmp_target_path[target_len], ".bmp");
            target_path = tmp_target_path;
        }
    } else {
        // FROM 0.3.0
        // Use the source file as the basis for the destination file name
        // if no destination file name is provided.
        // Determine the length of the source path minus any extension.
        // Only look for the extension's period in the file name, so that
        // periods in directory names (eg. `./` or `my.files/`) are ignored
        const char* name = strrchr(source_path, '/');
        name = (name == NULL) ? source_path : name + 1;
        const char* dot = strrchr(name, '.');
        size_t length = (dot != NULL && dot > name) ? (size_t)(dot - source_path) : strlen(source_path);

        // Allocate zeroed memory for the name and write in the source
        // name and then append the standard file extension
        target_path = calloc(length + 5, sizeof(char));
        if (target_path == NULL) {
            fprintf(stderr, "[ERROR] Could not create buffer for converted file\n");
            exit(1);
        }
        do_free_target_path = true;
        strncpy(target_path, source_path, length);
        strcpy(&target_path[0] + length, ".bmp");
    }

    // FROM 0.4.0
    // Use the `convert()` function
    int error = convert(source_path, target_path, &settings);
    if (error != 0) {
        bool is_source_error = (error == ERROR_COULD_NOT_OPEN_SOURCE_FILE ||
                                error == ERROR_NOT_NC100_SCREENSHOT_FILE ||
                                error == ERROR_COULD_NOT_CLOSE_SOURCE_FILE);
        show_error(error, is_source_error ? source_path : target_path);
    }

    // Free the generated-path memory
    if (do_free_target_path) free(target_path);

    // Exit with state
    exit(error);
}


/*
    Write a block of bytes to a file.

    - Parameters:
        - data:      Pointer to a header data.
        - outfile:   Pointer to open output file record.
        - byteCount: Number of bytes in the header data.
*/
int output_header_bytes(const char* data, FILE* outfile, const unsigned int byteCount) {

    for (unsigned int i = 0 ; i < byteCount ; ++i) {
        int result = fputc(data[i], outfile);
        if (result == EOF) return ERROR_COULD_NOT_WRITE_OUTPUT_FILE;
    }

    return ERROR_NONE;
}


/*
    Upscale pixel data.
    Currently we scale only by a factor of 3 (72dpi to 216dpi).

    FROM 0.2.0

    - Parameters:
        - source: Pointer to the raw bit per pixel data.
        - target: Pointer to the scaled byte per pixel data.
*/
void scale(const char* source, char* target) {

    // Buffer for the bit-per-pixel to byte-per-pixel conversion
    char tmp[UNSCALED_DATA_SIZE] = {0};

    // Convert each byte of the source into eight bytes, with one byte
    // per pixel in place of one byte per eight pixels.
    char* ptr = tmp;
    for (int row = 0 ; row < 64 ; ++row) {
        // Ignore the four-byte alignment padding in the source
        for (int col = 0 ; col < 60 ; ++col) {
            char byte = source[(63 - row) * 64 + col];
            for (int bit = 0 ; bit < 8 ; ++bit) {
                char pixel = (byte & (1 << (7 - bit))) >> (7 - bit);
                *ptr = pixel > 0 ? 0x01 : 0x00;
                ptr++;
            }
        }
    }

    // Delta values cover the eight bytes neighbouring the destination
    // byte mapped to a byte in the source buffer
    const int delta[9] = {-1441, -1440, -1439, -1, 0, 1, 1439, 1440, 1441};
    char* destinationPtr = target;
    ptr = tmp;

    for (unsigned int i = 0 ; i < UNSCALED_DATA_SIZE ; ++i) {
        char byte = *ptr;
        ptr++;

        if (i % UNSCALED_WIDTH == 0) {
            // On a new row, so move the pointer on three whole rows
            destinationPtr = target + 1 + (((i / UNSCALED_WIDTH) * SCALE_FACTOR) + 1) * SCALED_WIDTH;
        } else {
            destinationPtr += 3;
        }

        // Fill in the neighbours in the destination buffer
        for (unsigned int j = 0; j < 9 ; ++j) {
            char* neighbourPtr = destinationPtr + delta[j];
            *neighbourPtr = byte;
        }
    }
}


/*
    Convert a single screenshot file to BMP.

    FROM 0.4.0

    - Parameters:
        - inpath:   Pointer to the path to the source file.
        - outpath:  Pointer to the path to the destination file.
        - settings: Pointer to conversion settings.

    - Returns: 0 on success or an error value.
 */
int convert(const char* inpath, const char* outpath, const Settings* settings) {

    char original[RAW_DATA_SIZE] = {0};
    char scaled[SCALED_DATA_SIZE] = {0};
    FILE* infile = NULL;
    FILE* outfile = NULL;

    // FROM 0.5.0
    // Only accept source files named `*.x`, where `x` is a single ASCII
    // letter or digit, as saved by the NC100
    if (!hasNC100Extension(inpath)) return ERROR_NOT_NC100_SCREENSHOT_FILE;

    // Read in the Amstrad screen grab data
    infile = fopen(inpath, "rb");
    if (infile == NULL) return ERROR_COULD_NOT_OPEN_SOURCE_FILE;

    // FROM 0.5.0
    // If the target exists already, only overwrite if the user has allowed it
    if (fileExists(outpath) && settings->do_force == false) {
        fclose(infile); // Ignore error here as we're erroring anyway
        return ERROR_FILE_OVERWRITE_DISALLOWED;
    }

    int warned = 0;
    for (unsigned int row = 0 ; row < 64 ; ++row) {
        for (int col = 0 ; col < 64 ; ++col) {
            // Ignore the four NC100 padding bytes per row
            int byte = fgetc(infile);
            if (byte == EOF && warned == 0) {
                // File is truncated -- issue warning. Black lines on the output
                // file will convey there's a problem
                int size = row * 64 + col;
                fprintf(stderr, "[WARNING] file %s is truncated (%d vs 4096 bytes)\n", inpath, size);
                warned = 1;
            }
            if (col < 60) original[row * 64 + col] = byte;
        }
    }

    // Close the source file
    if (fclose(infile) == EOF) return ERROR_COULD_NOT_CLOSE_SOURCE_FILE;

    // Open for output
    outfile = fopen(outpath, "wb");
    if (outfile == NULL) return ERROR_COULD_NOT_OPEN_OUTPUT_FILE;

    // FROM 0.5.0
    // Work on per-conversion copies of the stock headers, so that changes made
    // for one conversion (e.g., scaling) don't leak into the next
    char bmp_header[sizeof(BMP_HEADER)];
    char dib_header[sizeof(DIB_V5_HEADER)];
    memcpy(bmp_header, BMP_HEADER, sizeof(BMP_HEADER));
    memcpy(dib_header, DIB_V5_HEADER, sizeof(DIB_V5_HEADER));

    if (settings->do_scale) {
        // Change standard BMP header values to match the scaled image
        unsigned int size = SCALED_DATA_SIZE + BMP_V5_HEADER_DATA_SIZE;
        bmp_header[BMP_HEADER_FILE_SIZE_INDEX]     = (char)(size & 0xFF);
        bmp_header[BMP_HEADER_FILE_SIZE_INDEX + 1] = (char)((size & 0xFF00) >> 8);
        bmp_header[BMP_HEADER_FILE_SIZE_INDEX + 2] = (char)((size & 0xFF0000) >> 16);

        dib_header[DIB_V5_HEADER_WIDTH_INDEX]      = (char)(SCALED_WIDTH & 0xFF);
        dib_header[DIB_V5_HEADER_WIDTH_INDEX + 1]  = (char)((SCALED_WIDTH & 0xFF00) >> 8);
        dib_header[DIB_V5_HEADER_HEIGHT_INDEX]     = (char)SCALED_HEIGHT;

        dib_header[DIB_V5_HEADER_BITS_PER_PIXEL_INDEX] = 8;

        size = SCALED_DATA_SIZE;
        dib_header[DIB_V5_HEADER_DATA_SIZE_INDEX]     = (char)(size & 0xFF);
        dib_header[DIB_V5_HEADER_DATA_SIZE_INDEX + 1] = (char)((size & 0xFF00) >> 8);
        dib_header[DIB_V5_HEADER_DATA_SIZE_INDEX + 2] = (char)((size & 0xFF0000) >> 16);

        dib_header[DIB_V5_HEADER_H_RESOLUTION_INDEX]     = 0x38;
        dib_header[DIB_V5_HEADER_H_RESOLUTION_INDEX + 1] = 0x21;
        dib_header[DIB_V5_HEADER_V_RESOLUTION_INDEX]     = 0x38;
        dib_header[DIB_V5_HEADER_V_RESOLUTION_INDEX + 1] = 0x21;
    }

    // Write out the BMP headers in order
    int result = output_header_bytes(bmp_header, outfile, sizeof(bmp_header));
    if (result != ERROR_NONE) goto fail;
    result = output_header_bytes(dib_header, outfile, sizeof(dib_header));
    if (result != ERROR_NONE) goto fail;
    result = output_header_bytes(settings->do_lcd ? BMP_CLT_LCD : BMP_CLT_WHITE, outfile, 8);
    if (result != ERROR_NONE) goto fail;

    if (settings->do_scale) {
        // Upscale the image using nearest neighbour mode
        scale(original, scaled);

        // Write out the scaled data
        for (unsigned int i = 0 ; i < SCALED_DATA_SIZE ; ++i) {
            if (fputc(scaled[i], outfile) == EOF) {
                result = ERROR_COULD_NOT_WRITE_OUTPUT_FILE;
                goto fail;
            }
        }
    } else {
        // Write out the raw data
        for (unsigned int row = 0 ; row < 64 ; ++row) {
            // Exclude the padding rows
            for (unsigned int col = 0 ; col < 60 ; ++col) {
                // Read in the byte from the bottom rather than the
                // top of the array, as BMP reverses Amstrad's row order
                uint8_t byte = original[(63 - row) * 64 + col];
                if (fputc(byte, outfile) == EOF) {
                    result = ERROR_COULD_NOT_WRITE_OUTPUT_FILE;
                    goto fail;
                }
            }
        }
    }

    // Close the file now we're done. A failure here usually means buffered
    // data could not be flushed, so the file is incomplete: remove it
    if (fclose(outfile) == EOF) {
        remove(outpath);
        return ERROR_COULD_NOT_CLOSE_OUTPUT_FILE;
    }

    return ERROR_NONE;

fail:
    // FROM 0.5.0
    // Don't leave a partially written BMP behind: it would be unusable, and
    // would block a re-run unless `--force` is used
    fclose(outfile); // Ignore error here as we're erroring anyway
    remove(outpath);
    return result;
}


/*
    Display an error message.

    FROM 0.4.0

    - Parameters:
        - error_code: The error to report.
        - info:       Pointer to extra message data
*/
void show_error(const int error_code, const char* info) {

    switch(error_code) {
        case ERROR_COULD_NOT_OPEN_SOURCE_FILE:
            fprintf(stderr, "[ERROR] Could not open Amstrad screenshot file %s\n", info);
            break;
        case ERROR_COULD_NOT_CLOSE_SOURCE_FILE:
            fprintf(stderr, "[ERROR] Could not close NC100 screenshot file %s\n", info);
            break;
        case ERROR_COULD_NOT_OPEN_OUTPUT_FILE:
            fprintf(stderr, "[ERROR] Could not create BMP file %s\n", info);
            break;
        case ERROR_COULD_NOT_WRITE_OUTPUT_FILE:
            fprintf(stderr, "[ERROR] Could not fully write BMP file %s\n", info);
            break;
        case ERROR_COULD_NOT_CLOSE_OUTPUT_FILE:
            fprintf(stderr, "[ERROR] Could not finish writing BMP file %s\n", info);
            break;
        case ERROR_FILE_OVERWRITE_DISALLOWED:
            fprintf(stderr, "[ERROR] Output file %s already exists -- use `--force` to overwrite\n", info);
            break;
        case ERROR_NOT_NC100_SCREENSHOT_FILE:
            fprintf(stderr, "[ERROR] %s is not an NC100 screenshot file (expected a single-character extension, e.g., `.a`)\n", info);
            break;
        default:
            fprintf(stderr, "[ERROR] Unknown.\n");
    }
}


/*
    Check if a file is present.

    FROM 0.5.0

    - Parameters:
        - path: The path to the file.

    - Returns: 1 if the file exists, otherwise 0.
 */
int fileExists(const char* path) {

    return (access(path, F_OK) == 0) ? 1 : 0;
}


/*
    Check that a path names an NC100 screenshot file, i.e., its file name
    ends in a period followed by exactly one ASCII letter or digit.

    FROM 0.5.0

    - Parameters:
        - path: The path to the file.

    - Returns: `true` if the extension is valid, otherwise `false`.
 */
bool hasNC100Extension(const char* path) {

    // Find the final period -- no period means no extension
    const char* dot = strrchr(path, '.');
    if (dot == NULL) return false;

    // The period must be in the file name, not in a directory name, and
    // must not be the file name's first character (ie. a dotfile)
    const char* name = strrchr(path, '/');
    name = (name == NULL) ? path : name + 1;
    if (dot <= name) return false;

    // Exactly one character must follow the period...
    char ext = dot[1];
    if (ext == '\0' || dot[2] != '\0') return false;

    // ...and it must be an ASCII letter or digit
    return (ext >= 'a' && ext <= 'z') || (ext >= 'A' && ext <= 'Z') || (ext >= '0' && ext <= '9');
}


/*
    Display help info.

    FROM 0.4.0
*/
void show_help(void) {

    fprintf(stdout, "notepad2bmp 0.5.0\n");
    fprintf(stdout, "Copyright © 2026, Tony Smith (@smittytone). Source code available under the MIT licence.\n\n");
    fprintf(stdout, "USAGE:\n");
    fprintf(stdout, "  notepad2bmp {source filename} [output filename] [options]\n\n");
    fprintf(stdout, "OPTIONS:\n");
    fprintf(stdout, "  -r | --rawsize    Output the screenshot at the source’s size.\n");
    fprintf(stdout, "  -f | --force      Overwrite an existing file of the same name as the output.\n");
    fprintf(stdout, "  -l | --lcd        Draw the screenshot with an LCD-style ‘olive’ style.\n");
    fprintf(stdout, "  -h | --help       This help screen.\n\n");
    fprintf(stdout, "NOTES:\n");
    fprintf(stdout, "  If no output filename is provided, the name of the source file is used.\n");
    fprintf(stdout, "  If no output filename extension is provided, .bmp is added.\n");
}
