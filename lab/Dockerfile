FROM gatepost-build:current
RUN apt-get update && apt-get install -y --no-install-recommends \
    iptables \
    iputils-arping \
    dnsmasq \
    isc-dhcp-client \
    libcurl4-openssl-dev \
    libssl-dev \
    curl \
    tshark \
    traceroute \
    && rm -rf /var/lib/apt/lists/*
COPY . /src
RUN cmake --preset debug \
    && cmake --build --preset debug \
    && python3 tools/gen_tickets.py 100 /src/lab/tickets.txt \
    && python3 tools/gen_binary_tickets.py /src/lab/data/tickets.gpb --count 500000
