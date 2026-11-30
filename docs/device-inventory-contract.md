# Device inventory and owner evidence

Device contract capability **2** extends `device/v1/device.proto` additively.
Existing DeviceState fields 1..7 and DeviceQueryResponse fields 1..4 retain their
wire numbers and types. Legacy owners omit the new evidence; omission does not
mean that samples are valid.

The owner publishes DeviceState on `/devices/<endpoint_id>/state`. Its header
identifies the robot, owner node, unique owner instance and advancing publication
sequence. `owner_start_time_unix_ns` identifies instance order on the local host.
`sample_sequence`, `sample_age_ms`, `sample_observed`, `sample_valid` describe real
observation progress. `communication_valid` and `communication_age_ms` describe
protocol communication separately. Set `observation_status_known` only when the
owner implements these semantics. A repeated snapshot must preserve the original
sample sequence and increasing source age. Ages are measured at the publisher;
receivers add elapsed local time, without comparing monotonic clocks across hosts.

The device manager publishes `/devices/inventory` as DeviceInventorySnapshot:

- `manager_session` matches header.source_instance; consumers check robot/source,
  session, sequence and their own receive timeout (`stale_after_ms`).
- `configured` distinguishes a manifest-backed view from unconfigured discovery.
- `devices` includes expected modules even if their owner never reported. Stable
  module_id identifies the installation position, endpoint_id identifies the
  runtime device, and owner identifies its publishing node.
- `required`, `installed`, `enabled` are separate facts. Check states are
  checking/available/waiting/missing/not_installed/disabled/stale/fault.
- `arrival_observed`/`arrival_age_ms` and `progress_observed`/`progress_age_ms`
  distinguish owner reporting from progress of valid samples.
- `initial_check_complete` means no entry is still checking. It does not mean
  every check passed. Required-device and feature readiness are observational;
  they are **not authenticated permissions to enable motors or resume tasks**.
- Uninstalled optional modules are normal. A communicating UWB anchor without a
  valid tag measurement may be waiting; ranging-dependent features remain blocked.

DeviceQueryResponse.inventory returns the same complete view through the existing
`/devices/query` service. Its devices/states arrays can be filtered by the query;
returned states are the manager's effective current view, not messages that may
be replayed as original owner publications. Descriptive DeviceInfo may be a
manifest placeholder before owner registration.

Bounds and timeouts are enforced by the implementation, not protobuf alone.
Current manager capacity is 64 modules/features, with up to 32 retired owner
sessions per module; the Web subscriber bounds snapshots to 60000 bytes and
checks its own source/session freshness. Device state and inventory topics are
local observation interfaces, not a new trusted cross-network control plane.
