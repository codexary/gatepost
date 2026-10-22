#!/usr/bin/env python3
"""State the certificate diagnostics expected of production device TLS."""
import datetime
import os
from pathlib import Path
import re
import select
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time


SOURCE = Path(__file__).resolve().parents[1]
CASE_NAMES = ('gate_hub_expired', 'hub_gate_expired', 'hub_gate_untrusted', 'status_peer',
              'dc_sync_expired', 'startup_hub', 'startup_gated')
FAILURES = 'gatepost_tls_handshake_failures_total'


class SetupError(Exception):
    pass


def run(command):
    try:
        return subprocess.run(command, check=True, capture_output=True, text=True,
                              timeout=10).stdout
    except (OSError, subprocess.SubprocessError) as exc:
        raise SetupError(f'{command[0]} failed: {exc}') from exc


def free_port():
    with socket.socket() as peer:
        peer.bind(('127.0.0.1', 0))
        return peer.getsockname()[1]


def environment(role):
    env = {key: value for key, value in os.environ.items()
           if not key.startswith('GATEPOST_')}
    env.update(GATEPOST_TLS_CA=str(role / 'ca.pem'),
               GATEPOST_TLS_CERT=str(role / 'chain.pem'),
               GATEPOST_TLS_KEY=str(role / 'key.pem'))
    return env


def expire_leaf(certs, role, work):
    """Use openssl ca so the validity dates can be set on OpenSSL 3.0."""
    target = work / ('expired_' + role)
    target.mkdir()
    (target / 'ca.pem').write_bytes((certs / role / 'ca.pem').read_bytes())
    key = target / 'key.pem'
    request = target / 'leaf.csr'
    leaf = target / 'leaf.crt'
    extensions = target / 'leaf.ext'
    san = ('DNS:hub.venue.lan,URI:urn:elsworne:gatepost:hub:hub01'
           if role == 'hub' else 'URI:urn:elsworne:gatepost:gate:gate1')
    eku = 'serverAuth,clientAuth' if role == 'hub' else 'clientAuth'
    extensions.write_text('basicConstraints=critical,CA:FALSE\n'
                          'keyUsage=critical,digitalSignature\n'
                          f'extendedKeyUsage={eku}\nsubjectAltName={san}\n'
                          'subjectKeyIdentifier=hash\n'
                          'authorityKeyIdentifier=keyid,issuer\n')
    run(['openssl', 'genpkey', '-algorithm', 'ED25519', '-out', str(key)])
    run(['openssl', 'req', '-new', '-key', str(key), '-out', str(request),
         '-subj', f'/CN=Gatepost TEST ONLY {role}'])
    database = target / 'index.txt'
    database.touch()
    (target / 'serial').write_text('1000\n')
    (target / 'newcerts').mkdir()
    config = target / 'ca.cnf'
    config.write_text('[ ca ]\ndefault_ca = venue\n[ venue ]\n'
                      f'database = {database}\nserial = {target / "serial"}\n'
                      f'new_certs_dir = {target / "newcerts"}\n'
                      f'certificate = {certs / "issuer/venue.crt"}\n'
                      f'private_key = {certs / "issuer/venue.key"}\n'
                      'default_md = default\npolicy = names\ncopy_extensions = none\n'
                      '[ names ]\ncommonName = supplied\n')
    now = datetime.datetime.now(datetime.timezone.utc)
    date = lambda days: (now + datetime.timedelta(days=days)).strftime('%y%m%d%H%M%SZ')
    run(['openssl', 'ca', '-batch', '-config', str(config), '-in', str(request),
         '-out', str(leaf), '-startdate', date(-2), '-enddate', date(-1),
         '-extfile', str(extensions)])
    valid_chain = (certs / role / 'chain.pem').read_bytes()
    marker = b'-----END CERTIFICATE-----'
    end = valid_chain.find(marker)
    if end < 0:
        raise SetupError(f'{role} valid chain has no leaf')
    remainder = valid_chain[end + len(marker):]
    if b'-----BEGIN CERTIFICATE-----' not in remainder:
        raise SetupError(f'{role} valid chain has no issuer')
    (target / 'chain.pem').write_bytes(leaf.read_bytes() + remainder)
    key.chmod(0o600)
    return target, leaf


def show_dates(name, certificate):
    dates = run(['openssl', 'x509', '-in', str(certificate), '-noout', '-dates']).strip()
    print(f'certificate {name}: {dates.replace(chr(10), " ")}', flush=True)


class Process:
    def __init__(self, command, env, log_path, stdin=False):
        self.log_file = log_path.open('wb')
        try:
            self.child = subprocess.Popen(command, env=env,
                                          stdin=subprocess.PIPE if stdin else subprocess.DEVNULL,
                                          stdout=subprocess.PIPE, stderr=self.log_file,
                                          bufsize=0, start_new_session=True)
        except BaseException:
            self.log_file.close()
            raise
        self.log_path = log_path

    def lines(self):
        self.log_file.flush()
        return self.log_path.read_text(errors='replace').splitlines()

    def wait_log(self, event, timeout=6, count=1):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            lines = [line for line in self.lines() if f'event={event} ' in line]
            if len(lines) >= count:
                return lines
            if self.child.poll() is not None:
                raise SetupError(f'{event}: process exited {self.child.returncode}')
            time.sleep(.05)
        raise SetupError(f'timed out waiting for {event}')

    def has_log(self, event, timeout=5, count=1):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if len(event_lines(self, event)) >= count:
                return True
            if self.child.poll() is not None:
                return False
            time.sleep(.05)
        return len(event_lines(self, event)) >= count

    def output_line(self, timeout=5):
        deadline = time.monotonic() + timeout
        data = bytearray()
        while not data.endswith(b'\n'):
            left = deadline - time.monotonic()
            if left <= 0 or not select.select([self.child.stdout], [], [], left)[0]:
                raise SetupError('process output timed out')
            byte = os.read(self.child.stdout.fileno(), 1)
            if not byte:
                raise SetupError(f'process exited before output: {self.child.poll()}')
            data.extend(byte)
            if len(data) > 1000:
                raise SetupError('process output line too long')
        return bytes(data)

    def stop(self):
        if self.child.poll() is None:
            try:
                os.killpg(self.child.pid, 15)
            except ProcessLookupError:
                pass
        try:
            self.child.communicate(timeout=3)
        except subprocess.TimeoutExpired:
            try:
                os.killpg(self.child.pid, 9)
            except ProcessLookupError:
                pass
            self.child.communicate(timeout=3)
        self.log_file.close()


class Relay:
    """Forward 8443 to the real stub and count TLS ClientHellos, not probes."""
    def __init__(self, upstream):
        self.upstream = upstream
        self.listener = socket.socket()
        self.listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.listener.bind(('127.0.0.1', 8443))
        self.listener.listen(16)
        self.listener.settimeout(.2)
        self.stop_event = threading.Event()
        self.condition = threading.Condition()
        self.hellos = 0
        self.sockets = set()
        self.workers = []
        self.errors = []
        self.thread = threading.Thread(target=self.serve, daemon=True)
        self.thread.start()

    def serve(self):
        while not self.stop_event.is_set():
            try:
                peer, _ = self.listener.accept()
            except socket.timeout:
                continue
            except OSError:
                if not self.stop_event.is_set():
                    self.errors.append('relay listener failed')
                break
            worker = threading.Thread(target=self.forward, args=(peer,), daemon=True)
            self.workers.append(worker)
            worker.start()

    def forward(self, peer):
        remote = None
        try:
            with self.condition:
                self.sockets.add(peer)
            peer.settimeout(1)
            try:
                first = peer.recv(1, socket.MSG_PEEK)
            except socket.timeout:
                return  # data-centre probe: TCP connect and close only
            if not first:
                return
            if first == b'\x16':
                with self.condition:
                    self.hellos += 1
                    self.condition.notify_all()
            remote = socket.create_connection(('127.0.0.1', self.upstream), timeout=2)
            with self.condition:
                self.sockets.add(remote)
            for sock in (peer, remote):
                sock.settimeout(2)
            deadline = time.monotonic() + 9
            while not self.stop_event.is_set() and time.monotonic() < deadline:
                readable, _, _ = select.select([peer, remote], [], [], .2)
                for source in readable:
                    data = source.recv(65536)
                    if not data:
                        return
                    target = remote if source is peer else peer
                    target.sendall(data)
        except (OSError, ValueError):
            pass  # the rejected TLS handshake closes both sides
        finally:
            with self.condition:
                self.sockets.discard(peer)
                if remote:
                    self.sockets.discard(remote)
            peer.close()
            if remote:
                remote.close()

    def wait_hellos(self, count, timeout):
        deadline = time.monotonic() + timeout
        with self.condition:
            while self.hellos < count:
                left = deadline - time.monotonic()
                if left <= 0:
                    return False
                self.condition.wait(left)
            return True

    def stop(self):
        self.stop_event.set()
        self.listener.close()
        with self.condition:
            for sock in tuple(self.sockets):
                try:
                    sock.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass
        self.thread.join(timeout=2)
        for worker in self.workers:
            worker.join(timeout=2)
        if self.thread.is_alive() or any(worker.is_alive() for worker in self.workers):
            raise SetupError('relay thread did not stop')
        if self.errors:
            raise SetupError(self.errors[0])


def fields(line):
    result = {}
    for token in line.split():
        if '=' not in token:
            return {}
        key, value = token.split('=', 1)
        result[key] = value
    result.pop('time', None)
    return result


def event_lines(process, event):
    return [line for line in process.lines() if f'event={event} ' in line]


def classify(name, actual, expected, old, alive=True):
    observed = [fields(line) for line in actual]
    if not alive:
        return 'unexpected', 'process stopped early'
    if observed == expected:
        return 'pass', f'{len(actual)} expected line(s)'
    if observed == old:
        return 'fails as today', f'{len(actual)} current line(s)'
    return 'unexpected', f'{len(actual)} line(s) with other fields'


def report(name, status, detail, lines):
    print(f'case {name}: {status}: {detail}', flush=True)
    for line in lines:
        print('  ' + re.sub(r'(^| )time=\S+ ?', r'\1', line).strip(), flush=True)


def client_context(certs, role):
    context = ssl.create_default_context(ssl.Purpose.SERVER_AUTH,
                                         cafile=str(certs / 'hub/ca.pem'))
    context.minimum_version = ssl.TLSVersion.TLSv1_3
    if role:
        context.load_cert_chain(str(role / 'chain.pem'), str(role / 'key.pem'))
    return context


def hub_client(port, certs, role):
    """Send HELLO gate1; True when the hub answered, False when it refused the handshake."""
    with socket.create_connection(('127.0.0.1', port), timeout=3) as raw:
        raw.settimeout(3)
        try:
            with client_context(certs, role).wrap_socket(raw,
                                                         server_hostname='hub.venue.lan') as tls:
                tls.settimeout(3)
                tls.sendall(b'GTP1\x02\x07\x00\x00\x00\x00\x00\x05\x00\x00\x00\x01gate1')
                return len(tls.recv(16)) == 16
        except (ssl.SSLError, ConnectionError, TimeoutError):
            return False  # expected: hub rejects the client certificate


def status_client_without_certificate(certs):
    """Offer no client certificate on 8444 and close as soon as the client side is done."""
    with socket.create_connection(('127.0.0.1', 8444), timeout=3) as raw:
        raw.settimeout(3)
        try:
            with client_context(certs, None).wrap_socket(raw, server_hostname='hub.venue.lan'):
                pass
        except (ssl.SSLError, ConnectionError, TimeoutError):
            pass


def failure_count(listener, reason):
    """The handshake failure counter from /metrics on 8081, or None when it is not exported."""
    with socket.create_connection(('127.0.0.1', 8081), timeout=2) as peer:
        peer.settimeout(2)
        peer.sendall(b'GET /metrics HTTP/1.1\r\nHost: 127.0.0.1:8081\r\nConnection: close\r\n\r\n')
        response = bytearray()
        while len(response) < 1048576:
            block = peer.recv(65536)
            if not block:
                break
            response.extend(block)
    head, separator, body = bytes(response).partition(b'\r\n\r\n')
    if not separator or not head.startswith(b'HTTP/1.1 200 '):
        raise SetupError(f'bad /metrics response: {head[:80]!r}')
    pattern = re.compile(re.escape(FAILURES) + r'\{([^}]*)\} (\S+)$')
    for line in body.decode(errors='replace').splitlines():
        match = pattern.match(line)
        if match and dict(re.findall(r'(\w+)="([^"]*)"', match.group(1))) == {
                'listener': listener, 'reason': reason}:
            return float(match.group(2))
    return None


def peer_matches(item, expected):
    return (set(item) == set(expected) and item['peer'].split(':')[0] == '127.0.0.1' and
            all(item[key] == expected[key] for key in expected if key != 'peer'))


def main(hub_binary, gated_binary):
    processes = []
    relay = None
    outcomes = {}
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        certs, foreign = work / 'certs', work / 'foreign'
        for root in (certs, foreign):
            run(['sh', str(SOURCE / 'lab/device-certs.sh'), str(root)])
        expired_hub, hub_leaf = expire_leaf(certs, 'hub', work)
        expired_gate, gate_leaf = expire_leaf(certs, 'gate1', work)
        for name, leaf in (('expired_hub', hub_leaf), ('expired_gate1', gate_leaf),
                           ('foreign_gate1', foreign / 'gate1/chain.pem')):
            show_dates(name, leaf)
        tickets = work / 'tickets.txt'
        tickets.write_text('GP-000000000001\n')
        data = work / 'tickets.gpb'
        data.write_bytes(b'GPST0001' + b'\0' * 64)
        stub_plain = free_port()
        while stub_plain == 8443:
            stub_plain = free_port()
        stub_tls = free_port()
        while stub_tls in (stub_plain, 8443):
            stub_tls = free_port()
        stub_log = (work / 'stub.log').open('wb')
        stub = subprocess.Popen([sys.executable, str(SOURCE / 'lab/stub.py'),
                                 '--data', str(data), '--plain-port', str(stub_plain),
                                 '--tls-port', str(stub_tls),
                                 '--credentials-dir', str(certs / 'dc')],
                                stdout=subprocess.DEVNULL, stderr=stub_log)
        processes.append(stub)
        try:
            deadline = time.monotonic() + 5
            while time.monotonic() < deadline:
                if stub.poll() is not None:
                    raise SetupError('data-centre stub exited at startup')
                try:
                    with socket.create_connection(('127.0.0.1', stub_tls), timeout=.2):
                        break
                except OSError:
                    time.sleep(.05)
            else:
                raise SetupError('data-centre stub startup timed out')
            relay = Relay(stub_tls)

            expired_port = free_port()
            env = environment(expired_hub)
            env.update(GATEPOST_SYNC='1', GATEPOST_DC_HOST='127.0.0.1',
                       GATEPOST_HTTP_VERBOSE='1',
                       GATEPOST_REPORT_FILE=str(work / 'expired-reports'))
            expired = Process([hub_binary, str(tickets), str(expired_port), 'pool'], env,
                              work / 'expired-hub.log')
            processes.append(expired)
            if not expired.output_line().startswith(b'listening='):
                raise SetupError('expired hub did not start listening')
            expired.wait_log('gate_listener')

            gate_env = environment(certs / 'gate1')
            gate_env.update(GATEPOST_OFFLINE_FILE=str(work / 'offline-valid'),
                            GATEPOST_TICKETS_URL='file:///nonexistent-gatepost-ticket-list')
            gate = Process([gated_binary, '--gate-id', 'gate1', '--hold-ms', '1',
                            '--hub', f'127.0.0.1:{expired_port}', str(tickets)],
                           gate_env, work / 'gate.log', stdin=True)
            processes.append(gate)
            gate.wait_log('hub_transport')
            for index in range(2):
                gate.child.stdin.write(b'GP-000000000001\n')
                gate.child.stdin.flush()
                gate.output_line()
                if index == 0:
                    time.sleep(2)
            gate.has_log('hub_link', timeout=5)
            lines = event_lines(gate, 'hub_link')
            expected = [{'level': 'WARN', 'event': 'hub_link', 'gate': 'gate1',
                         'state': 'offline', 'reason': 'certificate_expired'}]
            old = [dict(expected[0], reason='tls_handshake')]
            outcomes['gate_hub_expired'] = classify('gate_hub_expired', lines, expected, old,
                                                    gate.child.poll() is None)
            report('gate_hub_expired', *outcomes['gate_hub_expired'], lines)

            saw_sync = expired.has_log('dc_sync', timeout=12)
            if not relay.wait_hellos(1, 1):
                raise SetupError('sync logged a result without reaching the TLS stub')
            with relay.condition:
                first_cycle = relay.hellos
            second = relay.wait_hellos(first_cycle + 1, 26) if saw_sync else False
            if second:
                time.sleep(.5)
            lines = event_lines(expired, 'dc_sync')
            expected = [{'level': 'ERROR', 'event': 'dc_sync', 'state': 'failed',
                         'reason': 'connection'}]
            old = [{'level': 'ERROR', 'event': 'dc_sync', 'state': 'failed'}]
            receive_error = any('curl=56' in line
                                for line in event_lines(expired, 'dc_sync_attempt'))
            if saw_sync and second and relay.hellos >= 2 and receive_error:
                outcomes['dc_sync_expired'] = classify('dc_sync_expired', lines, expected, old,
                                                       expired.child.poll() is None)
            else:
                outcomes['dc_sync_expired'] = ('unexpected',
                                               f'{relay.hellos} ClientHello(s), '
                                               f'{len(lines)} sync line(s), '
                                               f'curl=56 seen={receive_error}')
            report('dc_sync_expired', *outcomes['dc_sync_expired'],
                   event_lines(expired, 'dc_sync_attempt') + lines)

            lines = event_lines(expired, 'tls_certificate')
            expected = [{'level': 'ERROR', 'event': 'tls_certificate', 'state': 'expired'}]
            outcomes['startup_hub'] = classify('startup_hub', lines, expected, [],
                                               expired.child.poll() is None)
            report('startup_hub', *outcomes['startup_hub'], lines)

            valid_port = free_port()
            valid_env = environment(certs / 'hub')
            valid_env.update(GATEPOST_STATUS='1')
            valid = Process([hub_binary, str(tickets), str(valid_port), 'pool'],
                            valid_env, work / 'valid-hub.log')
            processes.append(valid)
            if not valid.output_line().startswith(b'listening='):
                raise SetupError('valid hub did not start listening')
            valid.wait_log('gate_listener')
            valid.wait_log('ticket_listener')

            # Expired twice, valid once, expired again: one line per change of reason.
            expected_line = dict(level='WARN', event='tls_handshake', state='failed',
                                 reason='certificate_expired', peer='127.0.0.1')
            old_line = dict(level='WARN', event='tls_handshake', state='failed')
            accepted = []
            after_two = []
            for step, role in enumerate((expired_gate, expired_gate, certs / 'gate1', expired_gate)):
                before = len(event_lines(valid, 'tls_handshake'))
                accepted.append(hub_client(valid_port, certs, role))
                valid.has_log('tls_handshake', timeout=2, count=before + 1)
                if step == 1:
                    after_two = event_lines(valid, 'tls_handshake')
            lines = event_lines(valid, 'tls_handshake')
            observed = [fields(line) for line in lines]
            count = failure_count('gate', 'certificate_expired')
            detail = (f'{len(after_two)} line(s) after two expired, {len(lines)} in all, '
                      f'valid accepted={accepted[2]}, counter={count}')
            if valid.child.poll() is not None:
                outcome = ('unexpected', 'process stopped early')
            elif accepted != [False, False, True, False]:
                outcome = ('unexpected', detail)
            elif (len(after_two) == 1 and len(observed) == 2 and count == 3 and
                  all(peer_matches(item, expected_line) for item in observed)):
                outcome = ('pass', detail)
            elif observed == [old_line] * 3 and count is None:
                outcome = ('fails as today', detail)
            else:
                outcome = ('unexpected', detail)
            outcomes['hub_gate_expired'] = outcome
            report('hub_gate_expired', *outcome, lines)

            # No client certificate on 8444, closed at once: the line names the reason and peer.
            before = len(event_lines(valid, 'status_client'))
            status_client_without_certificate(certs)
            valid.has_log('status_client', timeout=3, count=before + 1)
            lines = event_lines(valid, 'status_client')[before:]
            observed = [fields(line) for line in lines]
            expected_status = dict(level='WARN', event='status_client', state='handshake_failed',
                                   reason='no_certificate', peer='127.0.0.1')
            peers = ','.join(item.get('peer', '-') for item in observed)
            if valid.child.poll() is not None:
                outcome = ('unexpected', 'process stopped early')
            elif len(observed) == 1 and peer_matches(observed[0], expected_status):
                outcome = ('pass', f'peer={peers}')
            elif (len(observed) == 1 and set(observed[0]) == {'level', 'event', 'state', 'peer'} and
                  observed[0]['state'] == 'handshake_failed'):
                outcome = ('fails as today', f'no reason, peer={peers}')
            else:
                outcome = ('unexpected', f'{len(lines)} line(s)')
            outcomes['status_peer'] = outcome
            report('status_peer', *outcome, lines)

            # A foreign CA on a hub of its own, so the expired case above cannot hide its line.
            foreign_port = free_port()
            foreign_hub = Process([hub_binary, str(tickets), str(foreign_port), 'pool'],
                                  environment(certs / 'hub'), work / 'foreign-hub.log')
            processes.append(foreign_hub)
            if not foreign_hub.output_line().startswith(b'listening='):
                raise SetupError('second valid hub did not start listening')
            foreign_hub.wait_log('gate_listener')
            accepted = hub_client(foreign_port, certs, foreign / 'gate1')
            foreign_hub.has_log('tls_handshake', count=1)
            lines = event_lines(foreign_hub, 'tls_handshake')
            observed = [fields(line) for line in lines]
            expected_line = dict(expected_line, reason='certificate_untrusted')
            if accepted:
                outcomes['hub_gate_untrusted'] = ('unexpected', 'the hub accepted the certificate')
            elif (len(observed) == 1 and peer_matches(observed[0], expected_line) and
                  foreign_hub.child.poll() is None):
                outcomes['hub_gate_untrusted'] = ('pass', '1 failed handshake')
            else:
                outcomes['hub_gate_untrusted'] = classify('hub_gate_untrusted', lines,
                                                          [expected_line], [old_line],
                                                          foreign_hub.child.poll() is None)
            report('hub_gate_untrusted', *outcomes['hub_gate_untrusted'], lines)

            startup_env = environment(expired_gate)
            startup_env.update(GATEPOST_OFFLINE_FILE=str(work / 'offline-expired'),
                               GATEPOST_TICKETS_URL='file:///nonexistent-gatepost-ticket-list')
            startup_gate = Process([gated_binary, '--gate-id', 'gate1', '--hold-ms', '1',
                                    '--hub', f'127.0.0.1:{valid_port}', str(tickets)],
                                   startup_env, work / 'startup-gate.log', stdin=True)
            processes.append(startup_gate)
            startup_gate.has_log('hub_transport')
            lines = event_lines(startup_gate, 'tls_certificate')
            expected = [{'level': 'ERROR', 'event': 'tls_certificate', 'state': 'expired'}]
            outcomes['startup_gated'] = classify('startup_gated', lines, expected, [],
                                                 startup_gate.child.poll() is None)
            report('startup_gated', *outcomes['startup_gated'], lines)
        finally:
            for process in reversed(processes):
                if isinstance(process, Process):
                    process.stop()
                elif process.poll() is None:
                    process.terminate()
                    try:
                        process.wait(timeout=3)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait(timeout=3)
            if relay:
                relay.stop()
            stub_log.close()
    states = [outcomes[name][0] for name in CASE_NAMES]
    if all(state == 'fails as today' for state in states):
        print('result: TLS failure logs give no certificate reason')
        return 1
    if all(state == 'pass' for state in states):
        print('result: TLS failure logs give the certificate reason')
        return 0
    print('result: mixed')
    return 1


if __name__ == '__main__':
    try:
        if len(sys.argv) != 3:
            raise SetupError('usage: test_tls_failure_reasons.py <gate-hub> <gated>')
        sys.exit(main(*map(os.path.abspath, sys.argv[1:])))
    except (SetupError, OSError, subprocess.SubprocessError) as exc:
        print(f'error: {exc}', flush=True)
        sys.exit(2)
