Branch: fix/mcp-reply-limit
Status: done
Pull request: pending
Files:
- tools/mcp/pinglymotion_mcp.js
- tests/test_mcp_node.py

## What

The MCP bridge stops reading an answer from PinglyMotion after 64 MB and returns a clear error, so it never holds an unbounded answer in memory.
