# PS5 USB-C to DisplayPort (and HDMI-ish)

A native payload that enables DisplayPort output through the PS5's front
USB-C port. The PS5 normally only offers DisplayPort over that port when it is for Playstation VR so this payload does 2 things:

1. Tells the USB-C controller which adapters are allowed to negotiate a
   DisplayPort link.
2. Switches the video output to USB-C once a monitor link is ready.

## How it works

The PS5 has two independent switches:

- **The USB-C controller** decides whether an attached adapter may negotiate
  DisplayPort at all. It only accepts a short list of adapter IDs, so the
  payload writes its own list (your adapter plus a few known ones).
- **VideoOut** decides where video goes: HDMI or USB-C. The payload flips
  this once the adapter reports a healthy link (valid EDID, lanes, rate).

After switching, the payload keeps running and checks the display once per
second. It is a monitor, not a daemon — it exits when the picture returns to
HDMI on its own, or when it gives up on USB-C:

- The display disconnects → it switches back to HDMI and exits.
- The link stays unusable for 10 seconds → it switches back to HDMI and
  exits.
- HDMI is already selected (by you or another process) → it exits quietly.

Keep HDMI plugged in for recovery. The controller's adapter list is cleared
on a full shutdown, so run the payload again after one if setup is needed.

## Build

Install the [PS5-Payload-SDK](https://github.com/ps5-payload-dev/sdk), then:

```sh
make PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk
```

The default SDK path is `~/ps5-payload-sdk`. Output is
`build/ps5-usbc-dp.elf`. GitHub Actions builds it on every push too.

## Run

1. Plug in your display adapter (and keep HDMI connected for recovery).
2. Run the ELF through your payload loader.
3. If the port is empty, it prompts you to connect the adapter (3 minutes).

Each run overwrites a single report at `/data/ps5-usbc-dp.log` — the first
place to look when something goes wrong. A lock file
(`/data/ps5-usbc-dp.lock`) prevents two copies from running at once; don't
delete it to "unlock" anything, the OS releases it when the payload exits.

**Before the first setup, unplug storage and other accessories from the
front port.** Registering an already-attached adapter can require the payload
to briefly reset the port, which would drop those devices.

## Adapter configuration

The built-in list covers the onn 7-port adapter (`057e:2003`). Other
adapters need a config file.

### Finding your adapter's ID

The PS5's USB-C controller recognizes adapters by their **USB-PD
identity** — the one the adapter's PD controller chip reports. A Mac can
read that directly, from the USB-C power-management registry:

1. Connect the adapter to the Mac's USB-C port (through a USB-C cable or
   dock, not just power).
2. Run this in Terminal:

   ```sh
   python3 - <<'PY'
   import plistlib, subprocess

   def walk(node):
       yield node
       for child in node.get("IORegistryEntryChildren", []):
           yield from walk(child)

   for root in plistlib.loads(
       subprocess.check_output(["ioreg", "-arlc", "AppleHPMDeviceHAL"])
   ):
       for port in walk(root):
           if port.get("IORegistryEntryName") != "Port-USB-C":
               continue
           for device in walk(port):
               if (
                   device.get("IORegistryEntryName") == "SOP"
                   or device.get("IOObjectClass") == "IOPortTransportComponentCCUSBPDSOP"
               ):
                   vid, pid = device.get("Vendor ID"), device.get("Product ID")
                   if isinstance(vid, int) and isinstance(pid, int):
                       print(
                           port.get("IORegistryEntryLocation"),
                           f"{vid:04x}:{pid:04x}"
                       )
   PY
   ```

3. Find the `Port-USB-C` entry that appeared when you connected the
   adapter. The script prints each match as `location VID:PID`. The
   vendor and product numbers come from that port's SOP device. Add
   that pair to the config. The onn adapter appeared on port 2 as
   `057e:2003`.

If the command prints several lines, compare output with the adapter
disconnected and connected to identify its port. If it prints no line,
make sure the adapter is connected to a Mac data-capable USB-C port and
try again. The PS5 itself does not expose this partner ID through its
USB device list.

**Why not just `system_profiler`?** It shows the adapter's *USB*
identity — the hub chip inside it — which is not always the PD identity.
The onn adapter is the proof: `system_profiler` sees a Genesys Logic
hub,

```text
    USB3.1 Hub:
      Vendor ID: 0x05e3   (Genesys Logic)
      Product ID: 0x0626
```

while the Mac's PD registry showed `057e:2003` for the same adapter.
The hub IDs describe its USB data devices. Use the PD identity from the
newly connected SOP entry for the config.


### Writing the config

Copy `ps5-usbc-dp.conf` to `/data/ps5-usbc-dp.conf` and list one ID per
line:

```text
057e:2003  # onn 7-port adapter
abcd:1234  # your adapter
```

- Four hex vendor digits, a colon, four hex product digits.
- Up to five IDs, file at most 1 KB. Comments (`#`) and blank lines are fine.
- The file **replaces** the built-in onn entry; three reference entries are
  always kept.
- No file → the onn adapter only. A file that exists but is broken → setup
  stops and the report says why.

## The gray screen

**Symptom:** unplug the USB-C display, plug it back in, and the screen goes gray instead of returning to USB-C.

**Solution:** Re-run the payload.

### Thanks/Credits

Big thanks to https://github.com/ps5-linux/ps5-linux-patches#usb-c-displayport for helping me understand how the USB-C Controller filters devices. Love you guys.

## License

MIT — use it, modify it, ship it. See [LICENSE](LICENSE).