/*
  Running GEOS operations without holding Ruby's global VM lock (GVL), so
  that other Ruby threads can run while GEOS computes.
*/

#ifndef RGEO_GEOS_NOGVL_INCLUDED
#define RGEO_GEOS_NOGVL_INCLUDED

#include <geos_c.h>

RGEO_BEGIN_C

/*
  A GEOS operation that runs without the GVL.

  It receives a GEOS context handle private to this call and must only call
  reentrant (`_r`) GEOS functions with it. It must not touch any Ruby object
  nor call any Ruby API. It may be called more than once (it is retried
  after a spurious wake-up), so it must have no side effect other than its
  return value. It returns NULL on failure.
*/
typedef void* (*rgeo_geos_nogvl_func)(GEOSContextHandle_t handle, void* data);

/*
  Calls func(handle, data) with the GVL released, on a fresh GEOS context,
  and returns its result.

  If func fails and GEOS reported an error, the matching RGeo error is
  raised. If func returns NULL without a GEOS error, NULL is returned.

  Ruby interrupts (Thread#raise, Thread#kill, signals) are honored: with
  GEOS >= 3.14 the GEOS operation is aborted and the interrupt processed
  right away. With older GEOS, the operation runs to completion first.

  Must be called with the GVL held. The caller is responsible for keeping
  alive (RB_GC_GUARD) every Ruby object owning GEOS data that func reads.
*/
void*
rgeo_geos_without_gvl(rgeo_geos_nogvl_func func, void* data);

RGEO_END_C

#endif
