#!/usr/bin/env python3
# MT25044 - Part D: Latency vs Thread Count Plot
# This script plots average latency (µs) against thread count for all three implementations

import matplotlib.pyplot as plt
import numpy as np

import csv
import os

def get_data_from_csv(filename, target_msg_size=16384):
    threads = []
    latencies = []
    
    if not os.path.exists(filename):
        print(f"Warning: {filename} not found, returning empty data")
        return [], []
        
    try:
        with open(filename, 'r') as f:
            reader = csv.DictReader(f)
            data_points = []
            for row in reader:
                try:
                    msg_size = int(row['MessageSize'])
                    if msg_size == target_msg_size:
                        t_count = int(row['ThreadCount'])
                        latency = float(row['Latency_us'])
                        data_points.append((t_count, latency))
                except (ValueError, KeyError):
                    continue
            
            data_points.sort(key=lambda x: x[0])
            
            if data_points:
                threads = [x[0] for x in data_points]
                latencies = [x[1] for x in data_points]
                
    except Exception as e:
        print(f"Error reading {filename}: {e}")
        
    return threads, latencies

# Using MessageSize=16KB as default for comparison
target_msg_size = 16384

# Files
# CSV files from Part C (Automated Experiment Script)
file_a1 = "MT25044_PartC_Results_TwoCopy.csv"
file_a2 = "MT25044_PartC_Results_OneCopy.csv"
file_a3 = "MT25044_PartC_Results_ZeroCopy.csv"

# Get data
threads_a1, latency_twocopy = get_data_from_csv(file_a1, target_msg_size)
threads_a2, latency_onecopy = get_data_from_csv(file_a2, target_msg_size)
threads_a3, latency_zerocopy = get_data_from_csv(file_a3, target_msg_size)

# Use found threads range or fallback
if threads_a1:
    thread_counts = threads_a1
elif threads_a2:
    thread_counts = threads_a2
elif threads_a3:
    thread_counts = threads_a3
else:
    thread_counts = []


# Create figure and axis
plt.figure(figsize=(10, 6))

# Plot data
plt.plot(thread_counts, latency_twocopy, marker='o', linewidth=2, 
         markersize=8, label='Two-Copy (send/recv)', color='#e74c3c')
plt.plot(thread_counts, latency_onecopy, marker='s', linewidth=2, 
         markersize=8, label='One-Copy (sendmsg/iovec)', color='#3498db')
plt.plot(thread_counts, latency_zerocopy, marker='^', linewidth=2, 
         markersize=8, label='Zero-Copy (MSG_ZEROCOPY)', color='#2ecc71')

# Customize plot
plt.xlabel('Number of Threads', fontsize=12, fontweight='bold')
plt.ylabel('Average Latency (µs)', fontsize=12, fontweight='bold')
plt.title('Network I/O Latency vs Thread Count\nMT25044 - GRS PA02', 
          fontsize=14, fontweight='bold', pad=20)
plt.legend(loc='upper left', fontsize=10, framealpha=0.9)
plt.grid(True, alpha=0.3, linestyle='--')

# Set x-axis ticks to show only actual thread counts
plt.xticks(thread_counts)

# Add system configuration annotation
config_text = 'System: Linux x86_64\nMessage Size: 16 KB\nDuration: 5s per test'
plt.text(0.98, 0.02, config_text, transform=plt.gca().transAxes,
         fontsize=9, verticalalignment='bottom', horizontalalignment='right',
         bbox=dict(boxstyle='round', facecolor='wheat', alpha=0.5))

# Tight layout
plt.tight_layout()

# Save plot
plt.savefig('MT25044_PartD_Latency_Plot.png', dpi=300, bbox_inches='tight')
print("Plot saved as: MT25044_PartD_Latency_Plot.png")

# plt.show()
