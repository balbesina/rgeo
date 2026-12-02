#include <ruby.h>

#include "preface.h"

#ifdef RGEO_GEOS_SUPPORTED

#include <ctype.h>
#include <string.h>

#include "errors.h"
#include "globals.h"

RGEO_BEGIN_C

VALUE rb_eRGeoError;
VALUE rb_eRGeoInvalidGeometry;
VALUE rb_eRGeoParseError;
VALUE rb_eRGeoUnsupportedOperation;
VALUE rb_eGeosError;

void
rgeo_init_geos_errors()
{
  VALUE error_module;

  error_module = rb_define_module_under(rgeo_module, "Error");
  rb_eRGeoError =
    rb_define_class_under(error_module, "RGeoError", rb_eRuntimeError);
  rb_eRGeoInvalidGeometry =
    rb_define_class_under(error_module, "InvalidGeometry", rb_eRGeoError);
  rb_eRGeoUnsupportedOperation =
    rb_define_class_under(error_module, "UnsupportedOperation", rb_eRGeoError);
  rb_eRGeoParseError =
    rb_define_class_under(error_module, "ParseError", rb_eRGeoError);
  rb_eGeosError =
    rb_define_class_under(error_module, "GeosError", rb_eRGeoError);
}

void
rgeo_raise_geos_error(const char* message)
{
  size_t size = strlen(message) + 1;
  char geos_full_error[size];
  memcpy(geos_full_error, message, size);

  // NOTE: strtok is destructive, geos_full_error is not to be used afterwards.
  char* geos_error = strtok(geos_full_error, ":");
  char* geos_message = strtok(NULL, ":");

  if (!geos_error) {
    rb_raise(rb_eGeosError, "Unknown GEOS error");
  }
  if (geos_message) {
    while (isspace(*geos_message))
      geos_message++;
  }

  if (streq(geos_error, "UnsupportedOperationException")) {
    rb_raise(rb_eRGeoUnsupportedOperation, "%s", geos_message);
  } else if (streq(geos_error, "IllegalArgumentException")) {
    rb_raise(rb_eRGeoInvalidGeometry, "%s", geos_message);
  } else if (streq(geos_error, "ParseException")) {
    rb_raise(rb_eRGeoParseError, "%s", geos_message);
  } else if (geos_message) {
    rb_raise(rb_eGeosError, "%s: %s", geos_error, geos_message);
  } else {
    rb_raise(rb_eGeosError, "%s", geos_error);
  }
}

RGEO_END_C

#endif // RGEO_GEOS_SUPPORTED
