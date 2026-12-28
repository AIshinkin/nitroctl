# Nitro Control

Monitor CPU and GPU temperatures and switch both fans between **Auto** and **Max** on an Acer Nitro 5 running Omarchy. Open the fan icon in the top bar for a quick check, or launch the Qt app for a five-minute graph and daily CSV logs.

[Русская инструкция](README.ru.md) · [Releases](https://github.com/AIshinkin/nitroctl/releases)

![Nitro Control showing a five-minute temperature graph and two fan speeds](docs/monitor.png)

*Qt interface with simulated readings.*

## Hardware support

Experimental, independent project. Tested on one **Acer Nitro AN517-41, BIOS V1.10** with a Ryzen 5 5600H, RTX 3060 Mobile and kernel 7.3.11-1-omarchy. The control module checks the model and BIOS. The monitor assumes this CPU sensor and NVIDIA PCI address. Keep these checks in place on other machines.

| Fan | Before | Max | Back on Auto |
| --- | ---: | ---: | ---: |
| CPU | 3,296 RPM | 5,084 RPM | 3,296 RPM |
| GPU | 4,225 RPM | 5,769 RPM | 4,225 RPM |

These measurements come from a short hardware test. **Max has no timeout.** Closing the popup or app leaves it running. Select Auto when finished. The driver requests Auto before suspend, hibernation or module unload if Max is active. The mode label reflects driver state. Check the RPM readings to confirm the fans responded.

## Try the monitor

Build as an ordinary user with CMake, a C++17 compiler, Qt 6 Base, Declarative, SVG and Wayland. GPU readings use NVIDIA's nvidia-smi. From a checkout or extracted release archive, run

```bash
bin/test
build/nitroctl
```

Temperatures work without the custom modules. The app logs samples every two seconds in `~/.local/share/nitroctl/` while open. R clears the graph only. Q closes the window. The bar widget polls only while expanded.

## Enable fan controls temporarily

Check your hardware first.

```bash
cat /sys/class/dmi/id/{sys_vendor,product_name,bios_version}
uname -r
```

On the tested configuration, install matching kernel headers and review the code in [driver](driver). Run `bin/enable` to build and load the two local modules with system authorization. The read module uses Acer Gaming WMI method 5. The control module sends two fixed commands via method 14. Each mode change requires authorization. Avoid running multiple fan controllers together.

External modules taint the running kernel and Secure Boot may reject unsigned modules. If Auto fails, stop heavy workloads and check the readings. The driver retries every three seconds while loaded. Reboot if it cannot restore automatic control. To remove the temporary modules, select Auto, verify RPM, close the app and run `sudo rmmod nitro_mode nitro_read`.

## Experimental Omarchy package

Download the named release archive, PKGBUILD and SHA256SUMS into an empty directory. Use the matching headers and install DKMS before building. The package and its module sources have been built locally. A clean DKMS installation and upgrades still need testing.

```bash
sha256sum -c SHA256SUMS
makepkg -si
dkms status
```

After verifying that DKMS installed the modules for the running kernel and unloading any temporary copies, run

```bash
sudo systemctl start nitroctl-drivers.service
nitroctl-bar
nitroctl
```

The bar command runs as your regular user. It backs up any existing local copy of the widget and places the fan icon beside the display control. To load the drivers on future boots, run `sudo systemctl enable nitroctl-drivers.service`. This does not select Max.

To uninstall, select Auto, run `omarchy plugin disable xak.nitro` and remove the widget symlink under `~/.config/omarchy/plugins/` after checking its target. Run `sudo systemctl disable --now nitroctl-drivers.service` and `sudo pacman -R nitroctl`.

## Development and credits

Run `bin/test` for the Qt tests and `omarchy plugin validate ./xak.nitro` for the widget manifest. Report the exact model, BIOS, kernel and observed behavior when filing an issue. Omit serial numbers and private logs.

Protocol references include [Linux acer-wmi](https://github.com/torvalds/linux/blob/master/drivers/platform/x86/acer-wmi.c) and [NitroSense Linux](https://github.com/napejoon/nitrosense-linux). The app and plugin use the [MIT license](LICENSE). The kernel modules use [GPL-2.0-only](https://www.gnu.org/licenses/old-licenses/gpl-2.0.html).
