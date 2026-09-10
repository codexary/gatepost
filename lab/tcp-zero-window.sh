#!/usr/bin/env bash
# A receiver that stops reading: capture the advertised window falling to zero and the sender's
# window probes. Both ends are sockets of this drill on the hub's loopback (port 7901), not the
# hub's listeners, whose deadlines would close the connection first.
set -euo pipefail
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
mkdir -p lab/captures/tcp-network
capture=lab/captures/tcp-network/zero-window.pcap
text=lab/captures/tcp-network/zero-window.txt
$compose exec -T hub uname -srm > "$text"
printf '%s\n' '$ docker compose -f lab/compose.yaml exec -T hub tcpdump -U -i lo -w /tmp/zero-window.pcap tcp port 7901' >> "$text"
capture_pid=$($compose exec -T hub sh -c \
  'tcpdump -U -i lo -w /tmp/zero-window.pcap tcp port 7901 >/tmp/tcpdump.log 2>&1 & echo $!')
sleep 1
$compose exec -T hub python3 -u -c "
import socket, subprocess, threading, time
listener = socket.socket(); listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
listener.bind(('127.0.0.1', 7901)); listener.listen()
reader = socket.socket(); reader.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
reader.connect(('127.0.0.1', 7901))  # connects and never reads
sender, _ = listener.accept()
def fill():
    try:
        while True:
            sender.send(b'x' * 65536)
    except OSError:
        pass
threading.Thread(target=fill, daemon=True).start()
for sample in range(1, 6):
    time.sleep(1)
    observed = subprocess.run(['ss', '-tio', 'state', 'established', '( sport = :7901 )'],
                              capture_output=True, text=True, check=True).stdout
    print(f'sample={sample} sender_socket', flush=True)
    print(observed, end='', flush=True)
" >> "$text"
$compose exec -T hub sh -c 'kill -INT "$1"' sh "$capture_pid"
sleep 1
$compose cp "hub:/tmp/zero-window.pcap" "$capture" >/dev/null
printf '%s\n' '$ tshark -r zero-window.pcap -Y tcp.analysis.zero_window or tcp.analysis.keep_alive' >> "$text"
docker run --rm -v "$PWD:/src" -w /src gatepost-venue:local \
  tshark -r /src/"$capture" \
  -Y 'tcp.analysis.zero_window || tcp.analysis.keep_alive' \
  -T fields -e frame.time -e ip.src -e tcp.srcport -e ip.dst -e tcp.dstport \
  -e tcp.window_size_value -e _ws.col.Info >> "$text"
grep -E 'ZeroWindow|Keep-Alive|timer:\(persist' "$text"
[ "$(grep -c 'TCP ZeroWindow' "$text")" -gt 0 ]
[ "$(grep -c 'TCP Keep-Alive' "$text")" -gt 0 ]
