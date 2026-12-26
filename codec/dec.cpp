// censor's libjpeg-turbo decoder entry point. Same shape as @jsquash/jpeg's
// (a std::string of JPEG bytes in, an ImageData-like {data, width, height}
// out) with one addition: a DCT scale denominator, so a 12 MP phone photo
// can be decoded straight to 1/2, 1/4 or 1/8 size without ever holding the
// full raster. libjpeg does the scaling inside the IDCT, so a baseline JPEG
// decodes in memory proportional to the OUTPUT size, not the input.
//
// Returns null on any decode error; the JS wrapper turns that into a
// caller-readable CensorError. EXIF orientation is left to the caller.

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

struct DecodeState {
  jpeg_decompress_struct cinfo{};
  censor_error_mgr jerr{};
  uint8_t* pixels = nullptr;
  size_t width = 0;
  size_t height = 0;
  bool created = false;
};

// Pure POD/C stage: no C++ objects with non-trivial destructors live across
// setjmp/longjmp, and all mutated state lives in `*st` (caller's stack frame).
static bool decode_jpeg_stage(const uint8_t* data, size_t size, int scale_denom, DecodeState* st) {
  st->cinfo.err = jpeg_std_error(&st->jerr.pub);
  st->jerr.pub.error_exit = censor_error_exit;
  st->jerr.pub.output_message = censor_output_message;
  if (setjmp(st->jerr.setjmp_buffer)) {
    return false;
  }

  st->created = true;
  jpeg_create_decompress(&st->cinfo);
  jpeg_mem_src(&st->cinfo, data, size);
  jpeg_read_header(&st->cinfo, TRUE);

  st->cinfo.out_color_space = JCS_EXT_RGBA;
  st->cinfo.scale_num = 1;
  st->cinfo.scale_denom = scale_denom;
  jpeg_calc_output_dimensions(&st->cinfo);

  jpeg_start_decompress(&st->cinfo);
  st->width = st->cinfo.output_width;
  st->height = st->cinfo.output_height;
  const size_t stride = st->width * 4;
  if (st->width == 0 || st->height == 0 || st->height > SIZE_MAX / stride) {
    return false;
  }
  st->pixels = static_cast<uint8_t*>(malloc(stride * st->height));
  if (!st->pixels) {
    return false;
  }
  while (st->cinfo.output_scanline < st->cinfo.output_height) {
    JSAMPROW row = st->pixels + static_cast<size_t>(st->cinfo.output_scanline) * stride;
    jpeg_read_scanlines(&st->cinfo, &row, 1);
  }
  jpeg_finish_decompress(&st->cinfo);
  return true;
}

val decode(std::string image_in, int scale_denom) {
  if (scale_denom != 1 && scale_denom != 2 && scale_denom != 4 && scale_denom != 8) {
    return val::null();
  }

  DecodeState st;
  const bool ok = decode_jpeg_stage(
      reinterpret_cast<const uint8_t*>(image_in.data()), image_in.size(), scale_denom, &st);
  if (st.created) jpeg_destroy_decompress(&st.cinfo);
  if (!ok) {
    free(st.pixels);
    return val::null();
  }

  // Copy out of WASM memory into a JS-owned array, then free the WASM side
  // so the linear memory can be reused by the next call.
  const size_t byte_len = st.width * st.height * 4;
  val data = val::global("Uint8ClampedArray").new_(typed_memory_view(byte_len, st.pixels));
  free(st.pixels);

  val result = val::object();
  result.set("data", data);
  result.set("width", static_cast<int>(st.width));
  result.set("height", static_cast<int>(st.height));
  return result;
}

EMSCRIPTEN_BINDINGS(censor_jpeg_dec) {
  function("decode", &decode);
}
