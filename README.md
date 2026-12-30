<p align="center">
    <img src="src/img/icon.png" alt="LAN Share Icon"/>
</p>

# LAN Share

**Source version: 1.3.2**

LAN Share is a cross-platform application for transferring files and folders over a local area network (LAN). It is built with Qt and C++ and does not require additional configuration on each device.

## Features

- Transfer single or multiple files and entire folders.
- Discover Dukto peers and exchange files with them using the native Dukto protocol on TCP/UDP port `4644`.
- Support multiple simultaneous receivers.
- Pause, resume, or cancel transfers.
- Modern main window with a device/status header and dedicated **Send files...** and **Send folders...** actions.
- Upload and download cards with active/total counters and helpful empty states.
- Adaptive light and dark themes. The header button switches the theme for the current session.
- Clearer transfer states, progress display, and receiver validation for incomplete or unsafe transfers.

## Requirements

- A C++17 compiler.
- Qt 5 development tools, including `qmake` and the Widgets and Network modules. Qt 5.15 is recommended.
- `make` or an equivalent build tool.

## Compiling from Source

### Debian / Ubuntu

Install the build dependencies:

```bash
sudo apt update
sudo apt install build-essential qt5-qmake qtbase5-dev
```

Clone the repository and build the application:

```bash
git clone https://github.com/algodelinux/LAN-Share.git
cd LAN-Share/src
qmake -o Makefile LANShare.pro
make -j"$(nproc)"
./LANShare
```

To test a pull request instead of the default branch, install GitHub CLI, authenticate with `gh auth login`, and run this from the repository root before building:

```bash
gh pr checkout <pr-number>
```

On Windows or macOS, open `src/LANShare.pro` with Qt Creator, select a Qt 5 kit, and use **Build → Run**.

## Usage

1. Connect both devices to the same local network, wired or wireless.
2. Launch LAN Share on both devices. To use a Dukto peer, launch Dukto instead and allow TCP/UDP port `4644` through the firewall.
3. On the sender, click **Send files...** or **Send folders...** in the header. Dukto devices are marked with **[Dukto]**.
4. Select one or more receivers in the **Select Receiver** dialog and confirm.
5. The receiver accepts incoming files automatically. Monitor progress in the upload and download cards.

The header shows the device name and whether the transfer server is listening. Use the **Dark** / **Light** button to change the theme for the current session. The upload and download cards show active and total transfer counts; when empty, they display guidance instead of a blank table.

## Installation Packages

Prebuilt packages may be available from the [upstream releases page](https://github.com/abdularis/LAN-Share/releases). Package availability can lag behind the source tree, so check the release version before installing. Binary package recipes can therefore still reference an older published release; this does not change the source version shown above. For the latest changes, use the source build instructions above.

For a downloaded Debian package, replace the filename with the package you downloaded and run:

```bash
sudo dpkg -i ./lanshare_<version>-1_amd64.deb
```

Arch Linux users can also consult the [AUR package](https://aur.archlinux.org/packages/lan-share-bin). Windows users can check the upstream releases page or [Softpedia](https://www.softpedia.com/get/Internet/File-Sharing/LAN-Share.shtml).

## Authors

See [AUTHORS](AUTHORS) for the original author and contributors.

## License

LAN Share is distributed under the GNU General Public License v3. See [LICENSE](LICENSE) for details.
