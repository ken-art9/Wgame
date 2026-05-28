# AIBlueprintMCP Blueprint Service Commands

`FAIBlueprintMCPBlueprintService::ExecuteTool(tool, args)` currently supports:

- `create_actor_blueprint`
  - args: `asset_path`, optional `parent_class` (default `/Script/Engine.Actor`)
- `add_member_variable` / `add_variable`
  - args: `asset_path|blueprint`, `name`, `type`, optional `subtype`, `default_value`, `expose_on_spawn`
- `add_function_graph`
  - args: `asset_path|blueprint`, `name`
- `add_begin_play_print_string`
  - args: `asset_path|blueprint`, optional `message`, `x`, `y`
- `compile_blueprint`
  - args: `asset_path|blueprint`, optional `save` or `save_after_compile`
- `describe_blueprint`
  - args: `asset_path|blueprint`

Command-style tools (parsed by `AIBlueprintMCPTypes`):

- `find_event_graph`
- `add_print_string_node`
- `connect_exec_pins`
- `save_blueprint`

You can call these either as:

1. `tool=<command_name>, args={...}`
2. `tool=execute_blueprint_command`, with `args.command=<command_name>`

Command-style args fields:

- `blueprint` / `blueprint_path` / `asset_path`
- optional `graph` (default `EventGraph`)
- optional `from_pin` (default `Then`), `to_pin` (default `Execute`)
- node identity supports node guid string, UObject node name, or node title match.
