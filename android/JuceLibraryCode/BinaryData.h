/* =========================================================================================

   This is an auto-generated file: Any edits you make may be overwritten!

*/

#pragma once

namespace BinaryData
{
    extern const char*   cat_jpg;
    const int            cat_jpgSize = 135577;

    extern const char*   targets_json;
    const int            targets_jsonSize = 320417;

    extern const char*   rooms_json;
    const int            rooms_jsonSize = 294;

    extern const char*   room_A_wav;
    const int            room_A_wavSize = 298362;

    extern const char*   room_B_wav;
    const int            room_B_wavSize = 767146;

    extern const char*   room_D_wav;
    const int            room_D_wavSize = 771722;

    // Number of elements in the namedResourceList and originalFileNames arrays.
    const int namedResourceListSize = 6;

    // Points to the start of a list of resource names.
    extern const char* namedResourceList[];

    // Points to the start of a list of resource filenames.
    extern const char* originalFilenames[];

    // If you provide the name of one of the binary resource variables above, this function will
    // return the corresponding data and its size (or a null pointer if the name isn't found).
    const char* getNamedResource (const char* resourceNameUTF8, int& dataSizeInBytes);

    // If you provide the name of one of the binary resource variables above, this function will
    // return the corresponding original, non-mangled filename (or a null pointer if the name isn't found).
    const char* getNamedResourceOriginalFilename (const char* resourceNameUTF8);
}
