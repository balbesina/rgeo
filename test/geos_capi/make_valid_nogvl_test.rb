# frozen_string_literal: true

# -----------------------------------------------------------------------------
#
# Tests for running make_valid without holding the GVL
#
# -----------------------------------------------------------------------------

require "test_helper"
require_relative "skip_capi"

class GeosMakeValidNoGVLTest < Minitest::Test # :nodoc:
  prepend SkipCAPI

  class Interrupted < StandardError; end

  def setup
    @factory = RGeo::Geos.factory
  end

  def test_make_valid_releases_gvl
    geom = overlapping_circles(150)
    worker = Thread.new { geom.make_valid }

    # While GEOS runs without the GVL, the worker is in a blocking region
    # (status "sleep") and this thread can keep running. If the GVL were
    # held, this loop could only resume once the worker is done.
    seen_blocking = false
    while worker.alive?
      if worker.status == "sleep"
        seen_blocking = true
        break
      end
      Thread.pass
    end

    assert(seen_blocking, "make_valid did not release the GVL")
    assert_equal(geom.make_valid, worker.value)
  end

  def test_make_valid_concurrent_results
    geom = overlapping_circles(60)

    %i[linework structure].each do |method|
      expected = geom.make_valid(method:)
      results = Array.new(4) { Thread.new { geom.make_valid(method:) } }.map(&:value)

      results.each { |result| assert_equal(expected, result) }
    end
  end

  def test_make_valid_error_raised_from_thread
    ring = @factory.parse_wkt("LINEARRING (0 0, 1 1, 0 1, 1 0, 0 0)")

    worker = Thread.new do
      Thread.current.report_on_exception = false
      ring.make_valid
    end

    assert_raises(RGeo::Error::UnsupportedOperation) { worker.join }
  end

  def test_make_valid_interruptible
    skip "Needs GEOS >= 3.14 to interrupt GEOS operations" unless geos_version_match(">= 3.14")

    geom = overlapping_circles(400) # make_valid takes well over a second.
    worker = Thread.new do
      Thread.current.report_on_exception = false
      geom.make_valid
    end
    Thread.pass until worker.status == "sleep" || !worker.alive?
    skip "make_valid finished before it could be interrupted" unless worker.alive?

    started = Process.clock_gettime(Process::CLOCK_MONOTONIC)
    worker.raise(Interrupted)
    assert_raises(Interrupted) { worker.join }
    elapsed = Process.clock_gettime(Process::CLOCK_MONOTONIC) - started

    # Valgrind slows everything down too much for a meaningful timing check.
    return if ENV["LD_PRELOAD"]&.include?("valgrind")

    assert_operator(elapsed, :<, 0.5, "make_valid was not interrupted promptly")
  end

  private

  # An invalid multipolygon made of n overlapping circles. The time make_valid
  # takes grows quickly with n.
  def overlapping_circles(count)
    rng = Random.new(42)
    circles = Array.new(count) { @factory.point(rng.rand * 100, rng.rand * 100).buffer(5) }
    @factory.multi_polygon(circles)
  end
end
