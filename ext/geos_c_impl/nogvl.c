/*
  Running GEOS operations without holding Ruby's global VM lock (GVL).

  The rest of the extension uses the global GEOS context (initGEOS), whose
  error handler raises Ruby exceptions directly. Neither is usable without
  the GVL: a GEOS context must only be used by one thread at a time, and
  Ruby's API must not be called without the GVL. Hence each call here gets
  its own GEOS context, with an error handler that only records the message.
  The Ruby exception is raised once the GVL is reacquired.
*/

#include "preface.h"

#ifdef RGEO_GEOS_SUPPORTED

#include <geos_c.h>
#include <ruby.h>
#include <ruby/atomic.h>
#include <ruby/thread.h>
#include <stdio.h>

#include "errors.h"
#include "nogvl.h"

RGEO_BEGIN_C

#ifdef RUBY_ATOMIC_LOAD
#define RGEO_ATOMIC_LOAD(var) RUBY_ATOMIC_LOAD(var)
#else
#define RGEO_ATOMIC_LOAD(var) RUBY_ATOMIC_FETCH_ADD(var, 0)
#endif

typedef struct
{
  GEOSContextHandle_t handle;
  rgeo_geos_nogvl_func func;
  void* data;
  void* result;
  // Whether func was called during the last attempt.
  int ran;
  // Set by the unblocking function, from another thread.
  rb_atomic_t interrupted;
  int has_error;
  char error[1024];
} nogvl_call;

// GEOS error handler of the private context. It runs without the GVL, so it
// only records the message.
static void
nogvl_error_handler(const char* message, void* userdata)
{
  nogvl_call* call = (nogvl_call*)userdata;
  if (call->has_error)
    return; // Keep the first error.
  snprintf(call->error, sizeof call->error, "%s", message);
  call->has_error = 1;
}

#ifdef RGEO_GEOS_SUPPORTS_CONTEXT_INTERRUPT
// Polled by GEOS at interruption points. A non-zero return value makes GEOS
// abort the operation (with an InterruptedException).
static int
nogvl_interrupt_callback(void* userdata)
{
  return RGEO_ATOMIC_LOAD(((nogvl_call*)userdata)->interrupted) != 0;
}

// Unblocking function: Ruby calls it, from another thread, when this thread
// has a pending interrupt.
static void
nogvl_unblock(void* arg)
{
  RUBY_ATOMIC_SET(((nogvl_call*)arg)->interrupted, 1);
}
#endif

static void*
nogvl_perform(void* arg)
{
  nogvl_call* call = (nogvl_call*)arg;
  call->ran = 1;
  call->result = call->func(call->handle, call->data);
  return NULL;
}

static VALUE
nogvl_run(VALUE arg)
{
  nogvl_call* call = (nogvl_call*)arg;
  rb_unblock_function_t* ubf = NULL;
#ifdef RGEO_GEOS_SUPPORTS_CONTEXT_INTERRUPT
  ubf = nogvl_unblock;
#endif

  for (;;) {
    call->ran = 0;
    call->result = NULL;
    call->has_error = 0;
    RUBY_ATOMIC_SET(call->interrupted, 0);

    // Unlike rb_thread_call_without_gvl, this variant does not call func if
    // an interrupt is already pending, and does not process interrupts on
    // return. Interrupts are processed below, once nothing can leak.
    rb_thread_call_without_gvl2(nogvl_perform, call, ubf, call);

    if (call->ran && !RGEO_ATOMIC_LOAD(call->interrupted))
      break;
    if (call->result)
      break; // Finished before noticing the interrupt.

    // Process the pending interrupt. This raises for Thread#raise,
    // Thread#kill and signals. If it returns, the wake-up was spurious:
    // retry.
    rb_thread_check_ints();
  }
  return Qnil;
}

static VALUE
nogvl_cleanup(VALUE arg)
{
  GEOS_finish_r(((nogvl_call*)arg)->handle);
  return Qnil;
}

void*
rgeo_geos_without_gvl(rgeo_geos_nogvl_func func, void* data)
{
  nogvl_call call;

  call.func = func;
  call.data = data;
  call.result = NULL;
  call.ran = 0;
  call.interrupted = 0;
  call.has_error = 0;
  call.error[0] = '\0';

  call.handle = GEOS_init_r();
  if (!call.handle) {
    rb_raise(rb_eNoMemError, "Unable to create a GEOS context");
  }
  GEOSContext_setErrorMessageHandler_r(call.handle, nogvl_error_handler, &call);
#ifdef RGEO_GEOS_SUPPORTS_CONTEXT_INTERRUPT
  GEOSContext_setInterruptCallback_r(
    call.handle, nogvl_interrupt_callback, &call);
#endif

  rb_ensure(nogvl_run, (VALUE)&call, nogvl_cleanup, (VALUE)&call);

  if (!call.result && call.has_error) {
    rgeo_raise_geos_error(call.error);
  }
  return call.result;
}

RGEO_END_C

#endif
