# AI Blueprint MCP

Editor-only plugin for controlled AI-assisted Blueprint edits in AAA58.

The plugin starts a local JSON endpoint when the editor loads:

- `GET http://127.0.0.1:8765/status`
- `POST http://127.0.0.1:8765/tool`

Legacy aliases are still accepted for compatibility:

- `GET /aibp/status`
- `POST /aibp/tool`

If `AuthToken` is set in config, requests must include either:

- `X-AIBlueprintMCP-Token: <token>`
- `Authorization: Bearer <token>`

Configure `bAutoStartServer`, `Port`, and `AuthToken` in `Plugins/AIBlueprintMCP/Config/DefaultAIBlueprintMCP.ini`.

## Tool Request Shape

```json
{
  "tool": "create_actor_blueprint",
  "args": {
    "asset_path": "/Game/AI/BP_AI_Test",
    "parent_class": "/Script/Engine.Actor"
  }
}
```

## Tools

- `create_actor_blueprint`
- `add_member_variable`
- `add_function_graph`
- `add_begin_play_print_string`
- `compile_blueprint`
- `describe_blueprint`
- `execute_blueprint_command`

## Example

```json
{
  "tool": "add_begin_play_print_string",
  "args": {
    "blueprint_path": "/Game/AI/BP_AI_Test",
    "message": "Created by AI Blueprint MCP"
  }
}
```

This layer intentionally exposes a small, explicit command set. Extend it by adding new commands in `FAIBlueprintMCPBlueprintService::ExecuteTool` instead of giving an AI direct access to `.uasset` bytes.
