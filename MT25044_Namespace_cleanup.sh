#!/bin/bash
# Cleanup network namespaces
# Usage: sudo bash cleanup_namespaces.sh

echo "Cleaning up network namespaces..."

ip netns del server_ns 2>/dev/null || true
ip netns del client_ns 2>/dev/null || true

echo "✓ Network namespaces removed!"
