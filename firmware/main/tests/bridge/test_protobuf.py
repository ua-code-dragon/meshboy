"""Runs the firmware's communicator (bridge.c) against the official Meshtastic
protobuf classes: every byte the client sends is parsed by them, every byte it
receives is produced by them. Two clients, two simulated radios, no hardware.

Usage: python3 test_protobuf.py <library>       needs: pip package "meshtastic"
"""
import ctypes
import hashlib
import sys

from meshtastic.protobuf import (admin_pb2, channel_pb2, config_pb2, mesh_pb2,
                                 module_config_pb2, portnums_pb2)

lib = ctypes.CDLL(sys.argv[1])
lib.br_last_text.restype = lib.br_peer.restype = ctypes.c_char_p
for f in ("br_chat", "br_bad", "br_unix"):
    getattr(lib, f).restype = ctypes.c_uint32
READY, OK, ALREADY = 3, 2, 3
CS_READ = 4
LoRa = config_pb2.Config.LoRaConfig
checks = fails = 0


def check(cond, what):
    global checks, fails
    checks += 1
    if not cond:
        fails += 1
        print("  FAIL", what)


def no_unknown(msg, what):
    """The client must not send a field the official definitions do not know."""
    again = type(msg)()
    again.CopyFrom(msg)
    again.DiscardUnknownFields()
    check(again.SerializeToString() == msg.SerializeToString(), f"unknown field in {what}")
    for field, value in msg.ListFields():
        if field.message_type and hasattr(value, "ListFields"):
            no_unknown(value, f"{what}.{field.name}")


class Radio:
    def __init__(self, i, node, name):
        self.i, self.node, self.name, self.short = i, node, name, "2ea0"
        self.rx, self.out, self.session, self.later = b"", [], False, []
        self.lora = LoRa(use_preset=True, hop_limit=3, tx_enabled=True, tx_power=22,
                         sx126x_rx_boosted_gain=True, ignore_incoming=[0x11223344])
        self.device = config_pb2.Config.DeviceConfig(node_info_broadcast_secs=10800,
                                                     tzdef="EET-2EEST,M3.5.0/3,M10.5.0/4")
        self.channel = channel_pb2.ChannelSettings(psk=b"\x01")
        self.channel.module_settings.position_precision = 13
        self.log, self.in_edit, self.time = [], False, 0

    def emit(self, **kw):
        m = mesh_pb2.FromRadio(id=len(self.out) + 1, **kw).SerializeToString()
        check(len(m) <= 512, "FromRadio size")
        self.out.append(b"\x94\xc3" + len(m).to_bytes(2, "big") + m)

    def user(self, r):
        return mesh_pb2.User(id=f"!{r.node:08x}", long_name=r.name, short_name=r.short, hw_model=90,
                             macaddr=b"123456", public_key=bytes([r.i + 1]) * 32)

    def sync(self, nonce, other):
        self.session = True
        self.emit(my_info=mesh_pb2.MyNodeInfo(my_node_num=self.node, min_app_version=30200,
                                             device_id=b"0123456789abcdef", pio_env="thinknode_m2"))
        self.emit(node_info=mesh_pb2.NodeInfo(num=self.node, user=self.user(self)))
        self.emit(metadata=mesh_pb2.DeviceMetadata(firmware_version="2.6.5.0d800b7", hw_model=90,
                                                  hasWifi=True, device_state_version=24))
        for n in range(8):
            self.emit(channel=channel_pb2.Channel(
                index=n, settings=self.channel if n == 0 else None, role=1 if n == 0 else 0))
        C = config_pb2.Config
        for c in (C(device=self.device), C(position=C.PositionConfig(position_broadcast_secs=900)),
                  C(power=C.PowerConfig(ls_secs=300)), C(network=C.NetworkConfig(ntp_server="x.y")),
                  C(display=C.DisplayConfig(screen_on_secs=60)), C(lora=self.lora),
                  C(bluetooth=C.BluetoothConfig(enabled=True, fixed_pin=123456)),
                  C(security=C.SecurityConfig(public_key=b"p" * 32, private_key=b"s" * 32,
                                              admin_key=[b"a" * 32], serial_enabled=True)),
                  C(sessionkey=C.SessionkeyConfig())):
            self.emit(config=c)
        M = module_config_pb2.ModuleConfig
        self.emit(moduleConfig=M(mqtt=M.MQTTConfig(address="mqtt.example", root="msh")))
        self.emit(moduleConfig=M(serial=M.SerialConfig(
            enabled=True, rxd=18, txd=8, mode=M.SerialConfig.PROTO, baud=M.SerialConfig.BAUD_115200)))
        self.emit(moduleConfig=M(telemetry=M.TelemetryConfig(device_update_interval=900)))
        self.emit(node_info=mesh_pb2.NodeInfo(num=other.node, user=self.user(other), snr=5.5,
                                             last_heard=1797800000, hops_away=1))
        for n in range(40):
            self.emit(node_info=mesh_pb2.NodeInfo(
                num=0x1000 + n, user=mesh_pb2.User(long_name=f"Node {n}", short_name="nnnn")))
        self.emit(fileInfo=mesh_pb2.FileInfo(file_name="/prefs/db.proto", size_bytes=1234))
        self.emit(config_complete_id=nonce)

    def packet(self, frm, to, pid, data):
        self.emit(packet=mesh_pb2.MeshPacket(**{"from": frm}, to=to, id=pid, decoded=data, rx_snr=-3.25,
                                             rx_rssi=-101, hop_limit=2, hop_start=3,
                                             rx_time=self.time, channel=0))

    def admin(self, data, pid):
        a = admin_pb2.AdminMessage.FromString(data.payload)
        no_unknown(a, "AdminMessage")
        kind = a.WhichOneof("payload_variant")
        self.log.append(kind)
        if kind == "set_config":
            part = a.set_config.WhichOneof("payload_variant")
            self.log[-1] += "." + part
            getattr(self, part).CopyFrom(getattr(a.set_config, part))
        elif kind == "set_channel":
            check(a.set_channel.index == 0 and a.set_channel.role == 1, "primary channel")
            self.channel.CopyFrom(a.set_channel.settings)
        elif kind == "set_owner":
            check(len(a.set_owner.short_name.encode()) <= 4, "short name length")
            self.name, self.short = a.set_owner.long_name, a.set_owner.short_name
        elif kind == "set_time_only":
            self.time = a.set_time_only
        elif kind == "commit_edit_settings":
            self.session = False
            self.later.append((now + 9000, lambda: self.emit(rebooted=True)))
        elif kind == "get_device_metadata_request":
            check(data.want_response, "ping wants a response")
            r = admin_pb2.AdminMessage(get_device_metadata_response=mesh_pb2.DeviceMetadata(
                firmware_version="2.6.5.0d800b7"), session_passkey=b"12345678")
            self.packet(self.node, self.node, 77, mesh_pb2.Data(
                portnum=portnums_pb2.ADMIN_APP, payload=r.SerializeToString(), request_id=pid))

    def write(self, data, other):
        self.rx += data
        while True:
            k = self.rx.find(b"\x94\xc3")
            if k < 0 or len(self.rx) < k + 4:
                break
            n = int.from_bytes(self.rx[k + 2:k + 4], "big")
            if len(self.rx) < k + 4 + n:
                break
            check(n + 4 <= 256, "frame fits the radio's receive buffer")
            body, self.rx = self.rx[k + 4:k + 4 + n], self.rx[k + 4 + n:]
            t = mesh_pb2.ToRadio.FromString(body)
            no_unknown(t, "ToRadio")
            kind = t.WhichOneof("payload_variant")
            if kind == "want_config_id":
                self.sync(t.want_config_id, other)
                continue
            check(kind == "packet", f"ToRadio.{kind}")
            p, d = t.packet, t.packet.decoded
            check(p.id != 0 and p.hop_limit == 3 and getattr(p, "from") == 0 and p.channel == 0, "packet header")
            if d.portnum == portnums_pb2.ADMIN_APP:
                check(p.to == self.node, "admin goes to our own node")
                self.admin(d, p.id)
            else:
                check(d.portnum == portnums_pb2.PRIVATE_APP and len(d.payload) <= 200, "data packet")
                other.later.append((now + 1500, lambda: other.packet(self.node, p.to, p.id, d)))
                if p.want_ack:
                    ack = mesh_pb2.Routing(error_reason=mesh_pb2.Routing.Error.NONE)
                    src = self.node if p.to == 0xFFFFFFFF else p.to
                    self.later.append((now + 2500, lambda: self.packet(src, self.node, 5, mesh_pb2.Data(
                        portnum=portnums_pb2.ROUTING_APP, payload=ack.SerializeToString(), request_id=p.id))))
            self.emit(queueStatus=mesh_pb2.QueueStatus(res=0, free=15, maxlen=16, mesh_packet_id=p.id))


now = 1000
radios = [Radio(0, 0x90E9A120, "Meshtastic a120"), Radio(1, 0x8FCF2EA0, "Meshtastic 2ea0")]
buf = (ctypes.c_uint8 * 4096)()


def run(ms):
    global now
    for _ in range(0, ms, 10):
        now += 10
        for r in radios:
            due = [f for t, f in r.later if t <= now]
            r.later = [(t, f) for t, f in r.later if t > now]
            for f in due:
                f()
            data, r.out = b"".join(r.out), []
            for k in range(0, len(data), 97):  # arbitrary chunks, as on a UART
                lib.br_rx(r.i, data[k:k + 97], len(data[k:k + 97]), now)
            lib.br_tick(r.i, now)
            n = lib.br_tx(r.i, buf, 4096)
            if n:
                r.write(bytes(buf[:n]), radios[1 - r.i])


lib.br_init(0, "Оленка".encode(), now)
lib.br_init(1, "Тарас".encode(), now)
run(3000)
fw, ch = ctypes.create_string_buffer(32), ctypes.create_string_buffer(16)
region, node = ctypes.c_uint32(), ctypes.c_uint32()
for r in radios:
    check(lib.br_state(r.i) == READY, "ready after the settings dump")
    psk = lib.br_radio(r.i, fw, ch, ctypes.byref(region), ctypes.byref(node))
    check(fw.value == b"2.6.5.0d800b7" and node.value == r.node and psk == 1, "radio identity")
    check(lib.br_bad(r.i) == 0, "no damaged frames")
check(lib.br_peer(0, radios[1].node) == b"Meshtastic 2ea0", "node list")

# settings: the values of the commands used on the bench, key from a passphrase
for i, nick in ((0, "Оленка"), (1, "Тарас")):
    before = LoRa.FromString(radios[i].lora.SerializeToString())
    check(lib.br_apply(i, nick.encode(), b"Meshboy", b"bridge test", now) == 1, "apply starts")
    run(25000)
    r = radios[i]
    check(lib.br_apply_result(i) == OK, f"read back equals what was written ({lib.br_apply_result(i)})")
    check(r.log == ["begin_edit_settings", "set_owner", "set_config.lora", "set_channel",
                    "commit_edit_settings"], f"order of admin messages {r.log}")
    L = r.lora
    check(L.region == LoRa.EU_868 and L.modem_preset == LoRa.LONG_FAST and L.use_preset and L.tx_enabled
          and L.hop_limit == 3 and L.channel_num == 0, "LoRa settings")
    check(L.tx_power == before.tx_power and L.sx126x_rx_boosted_gain and
          list(L.ignore_incoming) == [0x11223344], "other LoRa settings are kept")
    check(r.channel.name == "Meshboy" and r.channel.psk == hashlib.sha256(b"bridge test").digest()
          and r.channel.module_settings.position_precision == 13, "channel")
    check(r.device.role == config_pb2.Config.DeviceConfig.CLIENT and r.device.tzdef.startswith("EET"), "device")
    check(r.name == nick and nick.startswith(r.short), "owner")
    check(lib.br_apply(i, nick.encode(), b"Meshboy", b"bridge test", now) == ALREADY, "nothing left to change")

# chat through the official encoder and decoder, both directions
s = lib.br_chat(0, 0xFFFFFFFF, "Привіт усім".encode(), now)
run(15000)
check(lib.br_last_text(1).decode() == "Привіт усім" and lib.br_chat_status(0, s) == 3, "chat to everyone")
check(lib.br_peer(1, radios[0].node).decode() == "Оленка", "participant from a message")
s = lib.br_chat(1, radios[0].node, "Відповідь".encode(), now)
run(15000)
check(lib.br_last_text(0).decode() == "Відповідь" and lib.br_chat_status(1, s) == CS_READ, "addressed chat")
s = lib.br_chat(1, radios[0].node, ("ї" * 70).encode(), now)
run(15000)
check(lib.br_chat_status(1, s) == CS_READ and lib.br_last_text(0).decode() == "ї" * 70, "longest message")
radios[0].packet(0x1005, 0xFFFFFFFF, 99, mesh_pb2.Data(portnum=portnums_pb2.TEXT_MESSAGE_APP, payload=b"test message"))
run(100)
check(lib.br_last_text(0) == b"test message", "text sent with the meshtastic command line")

# clock and the link check
check(lib.br_set_time(0, 1797800000, now) == 1, "set time")
run(100)
check(radios[0].time == 1797800000, "set_time_only")
radios[0].log.clear()
run(300000)
check(radios[0].log.count("get_device_metadata_request") >= 5 and lib.br_state(0) == READY, "link checks")
radios[0].session = False
radios[0].emit(rebooted=True)
run(3000)
check(lib.br_state(0) == READY, "reconnects after a radio restart")
for r in radios:
    check(lib.br_bad(r.i) == 0, "no damaged frames at the end")
print(f"{checks} checks against the official protobufs, {fails} failures")
sys.exit(1 if fails else 0)
