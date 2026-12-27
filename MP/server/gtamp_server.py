#!/usr/bin/env python3
# GTA: San Andreas Linux port - multiplayer relay server.
# Pure standard-library, line based TCP protocol:
#   client -> server: H <name> <clotheshex> <weapon> <ammo> <armour> <health>
#                     S <x> <y> <z> <h> <hp> <ar> <w> <ammo> <clotheshex>
#                     C <text>
#   server -> client: I <yourid>
#                     P <id> <name>
#                     S <id> <name> <x> <y> <z> <h> <hp> <ar> <w> <ammo> <clotheshex>
#                     L <id>
#                     C <id> <text>
import argparse
import selectors
import socket
import sys
import time

MAX_CLIENTS = 32
MAX_LINE = 4096

# Gang territories (2D circles: id, name, x, y, radius). A player standing in a zone
# with the most alive recruited gang members owns that zone.
TERRITORIES = [
    (0, "Grove_Street", 2495.0, -1685.0, 130.0),
    (1, "Idlewood", 2000.0, -1720.0, 180.0),
    (2, "Jefferson", 2220.0, -1300.0, 160.0),
    (3, "Glen_Park", 2050.0, -1400.0, 150.0),
    (4, "Playa_del_Seville", 2700.0, -1200.0, 150.0),
    (5, "East_Los_Santos", 2600.0, -1500.0, 160.0),
    (6, "Willowfield", 2200.0, -2200.0, 170.0),
    (7, "Downtown_LS", 1550.0, -1680.0, 150.0),
]


def log(msg, logfile=None):
    line = "%s %s" % (time.strftime("%Y-%m-%d %H:%M:%S"), msg)
    print(line, flush=True)
    if logfile:
        try:
            logfile.write(line + "\n")
            logfile.flush()
        except Exception:
            pass


class Client:
    def __init__(self, cid, sock, addr):
        self.id = cid
        self.sock = sock
        self.addr = addr
        self.name = "player%d" % cid
        self.clothes = "-"
        self.weapon = 0
        self.ammo = 0
        self.armour = 0
        self.health = 100
        self.gang = 0
        self.inbuf = b""
        self.last_state = None
        self.hello = False

    def send(self, line):
        try:
            self.sock.sendall((line + "\n").encode("ascii", "replace"))
            return True
        except Exception:
            return False


class Server:
    def __init__(self, host, port, logfile=None):
        self.host = host
        self.port = port
        self.logfile = logfile
        self.clients = {}
        self.next_id = 1
        self.sel = selectors.DefaultSelector()
        self.territories = {z[0]: None for z in TERRITORIES}
        self.territory_sent = {}

    def make_listener(self):
        host = self.host
        candidates = []
        if host in ("::", "dual", "dualstack", "*"):
            # dual-stack: IPv6 socket with IPV6_V6ONLY=0 accepts IPv6 and IPv4-mapped clients
            candidates.append((socket.AF_INET6, "::", True, "[::]:%d (IPv4+IPv6)" % self.port))
            candidates.append((socket.AF_INET, "0.0.0.0", False, "0.0.0.0:%d (IPv4 only, IPv6 unavailable)" % self.port))
        elif host == "0.0.0.0":
            candidates.append((socket.AF_INET, "0.0.0.0", False, "0.0.0.0:%d (IPv4)" % self.port))
        elif ":" in host:
            candidates.append((socket.AF_INET6, host, False, "[%s]:%d (IPv6)" % (host, self.port)))
        else:
            candidates.append((socket.AF_INET, host, False, "%s:%d (IPv4)" % (host, self.port)))
        last_err = None
        for family, bind_host, dual, label in candidates:
            try:
                srv = socket.socket(family, socket.SOCK_STREAM)
                srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                if family == socket.AF_INET6 and dual:
                    try:
                        srv.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_V6ONLY, 0)
                    except OSError:
                        pass
                srv.bind((bind_host, self.port))
                srv.listen(16)
                srv.setblocking(False)
                return srv, label
            except OSError as e:
                last_err = e
                try:
                    srv.close()
                except Exception:
                    pass
        raise last_err if last_err else OSError("could not bind")

    def start(self):
        srv, label = self.make_listener()
        self.sel.register(srv, selectors.EVENT_READ, data=None)
        log("MP server listening on %s" % label, self.logfile)
        try:
            while True:
                events = self.sel.select(timeout=0.5)
                for key, _ in events:
                    if key.data is None:
                        self.accept(srv)
                    else:
                        self.read(key.data)
                self.update_territories()
        except KeyboardInterrupt:
            log("MP server shutting down", self.logfile)
        finally:
            self.close_all()

    def accept(self, srv):
        try:
            conn, addr = srv.accept()
        except Exception:
            return
        if len(self.clients) >= MAX_CLIENTS:
            try:
                conn.sendall(b"L 0\n")
                conn.close()
            except Exception:
                pass
            return
        conn.setblocking(False)
        cid = self.next_id
        self.next_id += 1
        cl = Client(cid, conn, addr)
        self.clients[cid] = cl
        self.sel.register(conn, selectors.EVENT_READ, data=cl)
        cl.send("I %d" % cid)
        shown = addr[0]
        if shown.startswith("::ffff:"):
            shown = shown[7:]
        log("client %d connected from %s" % (cid, shown), self.logfile)

    def broadcast(self, line, skip=None):
        for cid, cl in list(self.clients.items()):
            if cid == skip:
                continue
            if not cl.send(line):
                self.disconnect(cl, "send failed")

    def disconnect(self, cl, reason="disconnected"):
        if cl.id not in self.clients:
            return
        del self.clients[cl.id]
        try:
            self.sel.unregister(cl.sock)
        except Exception:
            pass
        try:
            cl.sock.close()
        except Exception:
            pass
        self.broadcast("L %d" % cl.id)
        log("client %d (%s) %s" % (cl.id, cl.name, reason), self.logfile)

    def read(self, cl):
        try:
            data = cl.sock.recv(8192)
        except BlockingIOError:
            return
        except Exception:
            self.disconnect(cl, "recv error")
            return
        if not data:
            self.disconnect(cl, "closed connection")
            return
        cl.inbuf += data
        if len(cl.inbuf) > MAX_LINE * 64:
            self.disconnect(cl, "buffer flood")
            return
        while b"\n" in cl.inbuf:
            raw, cl.inbuf = cl.inbuf.split(b"\n", 1)
            line = raw.decode("ascii", "replace").strip()
            if line:
                self.handle(cl, line)

    def handle(self, cl, line):
        parts = line.split(" ", 1)
        cmd = parts[0]
        rest = parts[1] if len(parts) > 1 else ""
        if cmd == "H":
            toks = rest.split()
            if not toks:
                return
            cl.name = sanitize_name(toks[0])
            if len(toks) > 1 and is_clothes_hex(toks[1]):
                cl.clothes = toks[1]
            if len(toks) > 2:
                cl.weapon = to_int(toks[2], 0)
            if len(toks) > 3:
                cl.ammo = to_int(toks[3], 0)
            if len(toks) > 4:
                cl.armour = to_int(toks[4], 0)
            if len(toks) > 5:
                cl.health = to_int(toks[5], 100)
            cl.hello = True
            log("client %d joined as %s" % (cl.id, cl.name), self.logfile)
            self.broadcast("P %d %s" % (cl.id, cl.name), skip=cl.id)
            for other in list(self.clients.values()):
                if other.id == cl.id or not other.last_state:
                    continue
                cl.send(other.last_state)
            for z in TERRITORIES:
                cl.send(self.territory_line(z))
        elif cmd == "S":
            toks = rest.split()
            if len(toks) < 9:
                return
            x, y, z, h = toks[0], toks[1], toks[2], toks[3]
            hp, ar, w, ammo = toks[4], toks[5], toks[6], toks[7]
            clothes = toks[8]
            gang = 0
            if len(toks) > 9:
                gang = max(0, min(999, to_int(toks[9], 0)))
            cl.gang = gang
            if is_clothes_hex(clothes):
                cl.clothes = clothes
            else:
                clothes = cl.clothes
            try:
                float(x); float(y); float(z); float(h)
            except ValueError:
                return
            line_out = "S %d %s %s %s %s %s %s %s %s %s %s %d" % (
                cl.id, cl.name, x, y, z, h, hp, ar, w, ammo, clothes, gang)
            cl.last_state = line_out
            self.broadcast(line_out, skip=cl.id)
        elif cmd == "E":
            ev = rest.strip()
            if ev:
                self.broadcast("E %d %s" % (cl.id, ev), skip=cl.id)
        elif cmd == "C":
            text = rest.strip()[:300]
            if text:
                log("chat %s: %s" % (cl.name, text), self.logfile)
                self.broadcast("C %d %s" % (cl.id, text))
        elif cmd == "Q":
            self.disconnect(cl, "quit")

    def territory_line(self, z):
        zid, name, zx, zy, rad = z
        owner = self.territories.get(zid)
        if owner is None:
            return "T %d %s 0 none 0 %.1f %.1f %.1f" % (zid, name, zx, zy, rad)
        return "T %d %s %d %s %d %.1f %.1f %.1f" % (
            zid, name, owner["id"], owner["name"], owner["gang"], zx, zy, rad)

    def update_territories(self):
        for z in TERRITORIES:
            zid, name, zx, zy, rad = z
            best = None
            best_gang = 0
            for cl in self.clients.values():
                if cl.gang <= 0 or not cl.last_state:
                    continue
                try:
                    parts = cl.last_state.split()
                    # S <id> <name> <x> <y> <z> ...
                    cx = float(parts[3]); cy = float(parts[4])
                except (ValueError, IndexError):
                    continue
                if (cx - zx) * (cx - zx) + (cy - zy) * (cy - zy) <= rad * rad:
                    if cl.gang > best_gang:
                        best_gang = cl.gang
                        best = cl
            if best is not None:
                prev = self.territories.get(zid)
                prev_key = None if prev is None else (prev["id"], prev["gang"])
                if prev_key != (best.id, best.gang):
                    self.territories[zid] = {"id": best.id, "name": best.name, "gang": best.gang}
                    line = self.territory_line(z)
                    log("territory %s now held by %s (gang members: %d)" % (name, best.name, best.gang), self.logfile)
                    self.broadcast(line)
                self.territory_sent[zid] = (best.id, best.gang)

    def close_all(self):
        for cl in list(self.clients.values()):
            try:
                self.sel.unregister(cl.sock)
            except Exception:
                pass
            try:
                cl.sock.close()
            except Exception:
                pass
        self.clients.clear()


def sanitize_name(name):
    keep = []
    for ch in name[:20]:
        if ch.isalnum() or ch in "_-":
            keep.append(ch)
    return "".join(keep) or "player"


def is_clothes_hex(s):
    if len(s) not in (240, 241):
        return False
    if s == "-":
        return False
    try:
        int(s, 16)
        return True
    except ValueError:
        return False


def to_int(s, default):
    try:
        return int(float(s))
    except ValueError:
        return default


def main():
    ap = argparse.ArgumentParser(description="GTA SA MP relay server")
    ap.add_argument("--host", default="::", help="bind address: :: dual-stack IPv4+IPv6 (default), 0.0.0.0 IPv4, ::1 local IPv6")
    ap.add_argument("--port", type=int, default=7777)
    ap.add_argument("--log", default=None)
    args = ap.parse_args()
    logfile = None
    if args.log:
        logfile = open(args.log, "a")
    Server(args.host, args.port, logfile).start()


if __name__ == "__main__":
    main()
