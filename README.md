# IoT-Academy Server Speed Test

A command-line network speed test tool written in C. It resolves and pings a large list of public speed test servers (Ookla-compatible), picks the best one based on latency and jitter, and measures download/upload throughput.

## Features

- Detects your public IP and approximate location via [ip-api.com](http://ip-api.com)
- Resolves hostnames from a bundled server list (`speedtest_server_list.json`), filters out private/non-public IPs, and measures TCP/HTTP latency in parallel using a pthread worker pool
- Selects the best server by comparing latency and jitter across the closest candidates
- Runs download and upload throughput tests against the selected (or a manually specified) server
- Supports manual testing against a specific host and port

## Requirements

- GCC (or a compatible C compiler)
- `libcurl`
- `libcjson`
- POSIX threads (`pthread`)
- Linux/Unix environment (uses POSIX APIs)

### Installing Dependencies

**Ubuntu / Debian:**

```bash
sudo apt update
sudo apt install build-essential libcurl4-openssl-dev libcjson-dev
```

**Fedora / RHEL:**

```bash
sudo dnf install gcc make libcurl-devel cjson-devel
```

**\*Arch Linux:**

```bash
sudo pacman -S gcc make curl cjson
```

## Build

```bash
make
```

This produces the binary at `bin/speedtest`.

To build and run in one step:

```bash
make run
```

To clean build artifacts:

```bash
make clean
```

## Usage

```
Usage: speedtest [OPTIONS]
Options:
 -h, --help                    Show this help message and exit
 -l, --location                Get user location (country)
 -s, --server                  Find closest server by your IP address
 -d, --download HOST [PORT]    Perform download speed test (default port: 8080)
 -u, --upload   HOST [PORT]    Perform upload speed test (default port: 8080)

Running without options performs an automated speed test.
```

### Examples

Run a full automated test (location lookup, server selection, download and upload):

```bash
./bin/speedtest
```

Show only your detected location:

```bash
./bin/speedtest -l
```

Find and display the closest server without running a test:

```bash
./bin/speedtest -s
```

Test download speed against a specific server:

```bash
./bin/speedtest -d speedtest.example.com 8080
```

Test upload speed against a specific server:

```bash
./bin/speedtest -u speedtest.example.com 8080
```

## How It Works

1. **Location lookup** — queries ip-api.com for the device's public IP and country.
2. **Server resolution** — reads `speedtest_server_list.json`, resolves each host to an IPv4 address, discards private/reserved IP ranges, and measures HTTP latency for each reachable server using a pool of worker threads.
3. **Best server selection** — sorts resolved servers by latency, then samples jitter on the top candidates to choose the server with the best combined latency/jitter profile.
4. **Throughput test** — performs an upload test followed by a download test against the chosen server and reports results in Mbps.

## Project Structure

```
include/       Header files (parser, locator, http_client, speedtest, cli)
src/           Source files
speedtest_server_list.json   Bundled list of public speed test servers
Makefile       Build configuration
```

## License

MIT License. See `LICENSE` for details.
