#!/usr/bin/env python3
"""Optional, local FLG knowledge MCP server."""

from mcp.server.fastmcp import FastMCP
from flg_ecosystem import search_knowledge, add_knowledge, archive_list

mcp = FastMCP("FLG Ecosystem Knowledge")

@mcp.tool()
def search_flg_knowledge(query: str, limit: int = 10) -> list:
    """Search the local FLG knowledge database."""
    return search_knowledge(query, limit)

@mcp.tool()
def save_flg_knowledge(title: str, body: str,
                       source: str = "", category: str = "general") -> str:
    """Save a supplied note to the local FLG knowledge database."""
    return add_knowledge(title, body, source, category)

@mcp.tool()
def list_flg_archives() -> list:
    """List explicitly created FLG source archives."""
    return archive_list()

if __name__ == "__main__":
    mcp.run(transport="stdio")
