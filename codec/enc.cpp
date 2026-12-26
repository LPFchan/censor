// censor's libjpeg-turbo encoder entry point. Takes an RGBA buffer and a
// quality, returns baseline JPEG bytes: no progressive, no Huffman-table
// optimization, no trellis (libjpeg-turbo has none). The tool re-encodes a
// photo once so the caller can forward it; mozjpeg-style size tuning cost
// seconds of CPU per megapixel in WASM and bought nothing here.

#include <emscripten/bind.h>
#include <emscripten/val.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdlib.h>
#include <string>

extern "C" {
#include "jpeglib.h"
}

using namespace emscripten;

struct censor_error_mgr {
  struct jpeg_error_mgr pub;
  jmp_buf setjmp_buffer;
};

static void censor_error_exit(j_common_ptr cinfo) {
  censor_error_mgr* err = reinterpret_cast<censor_error_mgr*>(cinfo->err);
  longjmp(err->setjmp_buffer, 1);
}

static void censor_output_message(j_common_ptr) {}

struct EncodeState {
  jpeg_compress_struct cinfo{};
  censor_error_mgr jerr{};
  unsigned char* out = nullptr;
  unsigned long out_size = 0;
  bool created = false;
};

// Pure POD/C stage: no C++ objects with non-trivial destructors live across
// setjmp/longjmp, and all mutated state lives in `*st` (caller's stack frame).
static bool encode_jpeg_stage(const uint8_t* pixels, int width, int height, int quality, EncodeState* st) {
  st->cinfo.err = jpeg_std_error(&st->jerr.pub);
  st->jerr.pub.error_exit = censor_error_exit;
  st->jerr.pub.output_message = censor_output_message;
  if (setjmp(st->jerr.setjmp_buffer)) {
    return false;
  }

  st->created = true;
  jpeg_create_compress(&st->cinfo);
  jpeg_mem_dest(&st->cinfo, &st->out, &st->out_size);
  st->cinfo.image_width = static_cast<JDIMENSION>(width);
  st->cinfo.image_height = static_cast<JDIMENSION>(height);
  st->cinfo.input_components = 4;
  st->cinfo.in_color_space = JCS_EXT_RGBA;
  jpeg_set_defaults(&st->cinfo);
  jpeg_set_quality(&st->cinfo, quality, TRUE);
  st->cinfo.optimize_coding = FALSE;
  st->cinfo.dct_method = JDCT_ISLOW;

  jpeg_start_compress(&st->cinfo, TRUE);
  const size_t stride = static_cast<size_t>(width) * 4;
  while (st->cinfo.next_scanline < st->cinfo.image_height) {
    JSAMPROW row = const_cast<JSAMPROW>(pixels + static_cast<size_t>(st->cinfo.next_scanline) * stride);
    jpeg_write_scanlines(&st->cinfo, &row, 1);
  }
  jpeg_finish_compress(&st->cinfo);
  return true;
}

val encode(std::string image_in, int width, int height, int quality) {
  if (width <= 0 || height <= 0 || image_in.size() != static_cast<size_t>(width) * height * 4) {
    return val::null();
  }

  EncodeState st;
  const bool ok = encode_jpeg_stage(
      reinterpret_cast<const uint8_t*>(image_in.data()), width, height, quality, &st);
  if (st.created) jpeg_destroy_compress(&st.cinfo);
  if (!ok) {
    free(st.out);
    return val::null();
  }

  val result = val::global("Uint8Array").new_(typed_memory_view(static_cast<size_t>(st.out_size), st.out));
  free(st.out);
  return result;
}

EMSCRIPTEN_BINDINGS(censor_jpeg_enc) {
  function("encode", &encode);
}
