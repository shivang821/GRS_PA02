#!/usr/bin/env python3
# MT25044 - Part D: Throughput vs Message Size Plot
# This script plots throughput (Gbps) against message size for all three implementations

import matplotlib.pyplot as plt
import numpy as np

import csv
import os

def get_data_from_csv(filename, target_threads=1):
    sizes = []
    throughputs = []
    
    if not os.path.exists(filename):
        print(f"Warning: {filename} not found, returning empty data")
        return [], []
        
    try:
        with open(filename, 'r') as f:
            reader = csv.DictReader(f)
            # Store tuples of (size, value) then sort
            data_points = []
            for row in reader:
                try:
                    t_count = int(row['ThreadCount'])
                    if t_count == target_threads:
                        size = int(row['MessageSize'])
                        tput = float(row['Throughput_Gbps'])
                        data_points.append((size, tput))
                except (ValueError, KeyError):
                    continue
            
            # Sort by message size
            data_points.sort(key=lambda x: x[0])
            
            # Unzip into lists
            if data_points:
                sizes = [x[0] for x in data_points]
                throughputs = [x[1] for x in data_points]
                print(f"Loaded {len(sizes)} points from {filename}")
            else:
                print(f"No data points finding for ThreadCount={target_threads} in {filename}")
                
    except Exception as e:
        print(f"Error reading {filename}: {e}")
        
    return sizes, throughputs

# Message sizes will be derived from data, but we need common scale
# Using ThreadCount=1 as default for comparison
target_threads = 1
print(f"Generating Throughput Plot for ThreadCount={target_threads}...")


# Files
# CSV files from Part C (Automated Experiment Script)
file_a1 = "MT25044_PartC_Results_TwoCopy.csv"
file_a2 = "MT25044_PartC_Results_OneCopy.csv"
file_a3 = "MT25044_PartC_Results_ZeroCopy.csv"

# Get data
sizes_a1, throughput_twocopy = get_data_from_csv(file_a1, target_threads)
sizes_a2, throughput_onecopy = get_data_from_csv(file_a2, target_threads)
sizes_a3, throughput_zerocopy = get_data_from_csv(file_a3, target_threads)

# Convert sizes to KB for plotting (use A1's sizes if available, else others)
if sizes_a1:
    message_sizes_kb = [s/1024 for s in sizes_a1]
elif sizes_a2:
    message_sizes_kb = [s/1024 for s in sizes_a2]
elif sizes_a3:
    message_sizes_kb = [s/1024 for s in sizes_a3]
else:
    # Fallback if no data found
    message_sizes_kb = []


# Create figure and axis
plt.figure(figsize=(10, 6))

# Plot data
plt.plot(message_sizes_kb, throughput_twocopy, marker='o', linewidth=2, 
         markersize=8, label='Two-Copy (send/recv)', color='#e74c3c')
plt.plot(message_sizes_kb, throughput_onecopy, marker='s', linewidth=2, 
         markersize=8, label='One-Copy (sendmsg/iovec)', color='#3498db')
plt.plot(message_sizes_kb, throughput_zerocopy, marker='^', linewidth=2, 
         markersize=8, label='Zero-Copy (MSG_ZEROCOPY)', color='#2ecc71')

# Customize plot
plt.xlabel('Message Size (KB)', fontsize=12, fontweight='bold')
plt.ylabel('Throughput (Gbps)', fontsize=12, fontweight='bold')
plt.title('Network I/O Throughput vs Message Size\nMT25044 - GRS PA02', 
          fontsize=14, fontweight='bold', pad=20)
plt.legend(loc='upper left', fontsize=10, framealpha=0.9)
plt.grid(True, alpha=0.3, linestyle='--')

# Set x-axis to log scale for better visualization
plt.xscale('log', base=2)

# Add system configuration annotation
config_text = 'System: Linux x86_64\nThreads: 4\nDuration: 5s per test'
plt.text(0.98, 0.02, config_text, transform=plt.gca().transAxes,
         fontsize=9, verticalalignment='bottom', horizontalalignment='right',
         bbox=dict(boxstyle='round', facecolor='wheat', alpha=0.5))

# Tight layout
plt.tight_layout()

# Save plot
plt.savefig('MT25044_PartD_Throughput_Plot.png', dpi=300, bbox_inches='tight')
print("Plot saved as: MT25044_PartD_Throughput_Plot.png")

# plt.show()
