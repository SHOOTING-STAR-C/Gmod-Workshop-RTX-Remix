# removehalo.lua

Client autorun in RTX sessions. The wrapper passes ordinary halo submissions to the original
function when the stock DX9 family is active, including on level 90. This works before any
particular shader version is observed. It suppresses submissions while tracing. It has no
configuration, file output or process exit code.
