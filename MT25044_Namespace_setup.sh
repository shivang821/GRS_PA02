#!/bin/bash
# Setup network namespaces for testing
# Usage: sudo bash setup_namespaces.sh

set -e

echo "Setting up network namespaces..."

# Cleanup any existing namespaces
ip netns del server_ns 2>/dev/null || true
ip netns del client_ns 2>/dev/null || true

# Create namespaces
ip netns add server_ns
ip netns add client_ns

# Create veth pair
ip link add veth_srv type veth peer name veth_cli

# Assign to namespaces
ip link set veth_srv netns server_ns
ip link set veth_cli netns client_ns

# Configure IPs
ip netns exec server_ns ip addr add 10.200.1.1/24 dev veth_srv
ip netns exec client_ns ip addr add 10.200.1.2/24 dev veth_cli

# Bring up interfaces
ip netns exec server_ns ip link set veth_srv up
ip netns exec client_ns ip link set veth_cli up
ip netns exec server_ns ip link set lo up
ip netns exec client_ns ip link set lo up

echo "✓ Network namespaces configured!"
echo ""
echo "Server IP: 10.200.1.1 (in server_ns)"
echo "Client IP: 10.200.1.2 (in client_ns)"
echo ""
echo "To run server: sudo ip netns exec server_ns ./MT25044_PartA_A1_Server 9000 4096 10"
echo "To run client: sudo ip netns exec client_ns ./MT25044_PartA_A1_Client 10.200.1.1 9000 1024 10 2"
echo ""
echo "To cleanup: sudo bash cleanup_namespaces.sh"
