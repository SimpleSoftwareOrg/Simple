# factory.root

The `factory` binary (`simple//apps/factory/root:factory`) and its `hostsim` test. `main.c` calls
`root_main(&factory_root_config, count, words)`.

In part one, sign-in uses today's `issuer_kind` (`FACTORY_MCP_SIGNIN_ISSUER`) and `keys_selector`
(`signin.keys`) path, and there is no UI endpoint.
