FROM ruby:latest

# Empty: use the distribution's libgeos-dev. Otherwise, build that GEOS
# version from source, e.g. `--build-arg GEOS_VERSION=3.14.1`.
ARG GEOS_VERSION=
# Not /, where the repository's bin/ would clash with the system's /bin.
ARG work_dir=/app

RUN apt-get update -qq \
 && apt-get install -yqq valgrind \
 && if [ -z "$GEOS_VERSION" ]; then \
      apt-get install -yqq libgeos-dev; \
    else \
      apt-get install -yqq cmake bzip2; \
    fi

RUN if [ -n "$GEOS_VERSION" ]; then \
      set -e; cd /tmp; \
      wget -q "https://download.osgeo.org/geos/geos-${GEOS_VERSION}.tar.bz2"; \
      tar xjf "geos-${GEOS_VERSION}.tar.bz2"; \
      cmake -S "geos-${GEOS_VERSION}" -B geos-build -DCMAKE_BUILD_TYPE=Release \
            -DBUILD_TESTING=OFF -DCMAKE_INSTALL_PREFIX=/usr/local; \
      cmake --build geos-build -j"$(nproc)"; \
      cmake --install geos-build; \
      ldconfig; \
      rm -rf /tmp/geos-*; \
    fi

WORKDIR ${work_dir}

COPY Gemfile rgeo.gemspec ./
COPY lib/rgeo/version.rb ./lib/rgeo/
RUN bundle install

COPY . .
RUN geos-config --version && rake compile

CMD ["rake", "test:valgrind"]
