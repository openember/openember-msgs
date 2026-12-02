# Board resources contract (board/v1)

`openember.msgs.board.v1` describes generic Linux mainboard resources, independent of robot type or vendor. Implemented by OpenEmber board_manager. The contract capability is `OPENEMBER_BOARD_CONTRACT_VERSION=1`.

`/board/state` publishes BoardStateSnapshot with robot, host, board, service instance, increasing sequence, online and expiry metadata. GPIO, serial, USB and storage sections each carry Observation validity, sampling time and diagnostic. An empty list from a valid section means no observed items; an invalid section does not prove absence. Initial GPIO configuration is separate from value_valid/on readback. A logical GPIO readback does not prove downstream supply voltage.

Serial users_complete=false explicitly means process visibility was incomplete; no user in that case must not be rendered as idle. USB speed is in Mbps. Storage sizes are bytes, usage_ratio is 0..1 only when usage_valid. Unmounted volumes retain unknown usage. USB attachment is inherited by child partitions.

`/board/rpc` accepts BoardRequest and returns BoardReply. A private local process token authenticates every request. Mutating operations additionally bind to the service instance, expire on the host monotonic clock, identify an actor and use a bounded request ID. Operations are status (cached snapshot), refresh (schedule a named section), and set_gpio (set a configured logical id). Reply states are complete, failed, unknown. A lost write reply never authorizes automatic write replay; inspect fresh state. Completed request IDs are retained for at least their request validity, and conflicting payloads are rejected. Tokens are never included in snapshots, replies, browser payloads or logs.

Web roles are enforced by the Web server, not by a browser-supplied field or by hiding a menu. The local authenticated gateway supplies actor. Product policy decides whether an operation requires additional machine state; this contract does not grant motor authority or define motion interlocks.
