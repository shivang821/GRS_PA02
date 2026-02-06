#!/usr/bin/env python3
# MT25044 - Part D: Cache Misses vs Message Size Plot
# This script plots L1 and LLC cache misses against message size for all three implementations

import matplotlib.pyplot as plt
import numpy as np

import csv
import os

def get_data_from_csv(filename, target_threads=1):
    sizes = []
    l1_misses = []
    llc_misses = []
    
    if not os.path.exists(filename):
        print(f"Warning: {filename} not found, returning empty data")
        return [], [], []
        
    try:
        with open(filename, 'r') as f:
            reader = csv.DictReader(f)
            data_points = []
            for row in reader:
                try:
                    t_count = int(row['ThreadCount'])
                    if t_count == target_threads:
                        size = int(row['MessageSize'])
                        l1 = float(row['L1CacheMisses'])
                        llc = float(row['LLCCacheMisses'])
                        data_points.append((size, l1, llc))
                except (ValueError, KeyError):
                    continue
            
            data_points.sort(key=lambda x: x[0])
            
            if data_points:
                sizes = [x[0] for x in data_points]
                l1_misses = [x[1] for x in data_points]
                llc_misses = [x[2] for x in data_points]
                
    except Exception as e:
        print(f"Error reading {filename}: {e}")
        
    return sizes, l1_misses, llc_misses

# Using ThreadCount=1 as default for comparison
target_threads = 1

# Files
# CSV files from Part C (Automated Experiment Script)
file_a1 = "MT25044_PartC_Results_TwoCopy.csv"
file_a2 = "MT25044_PartC_Results_OneCopy.csv"
file_a3 = "MT25044_PartC_Results_ZeroCopy.csv"

# Get data
sizes_a1, l1_misses_twocopy, llc_misses_twocopy = get_data_from_csv(file_a1, target_threads)
sizes_a2, l1_misses_onecopy, llc_misses_onecopy = get_data_from_csv(file_a2, target_threads)
sizes_a3, l1_misses_zerocopy, llc_misses_zerocopy = get_data_from_csv(file_a3, target_threads)

# Convert sizes to KB for plotting
if sizes_a1:
    message_sizes_kb = [s/1024 for s in sizes_a1]
elif sizes_a2:
    message_sizes_kb = [s/1024 for s in sizes_a2]
elif sizes_a3:
    message_sizes_kb = [s/1024 for s in sizes_a3]
else:
    message_sizes_kb = []


# Create figure with two subplots
fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(14, 6))

# Plot L1 Cache Misses
ax1.plot(message_sizes_kb, [x if x > 0 else 0.1 for x in l1_misses_twocopy], marker='o', linewidth=2, 
         markersize=8, label='Two-Copy', color='#e74c3c')
ax1.plot(message_sizes_kb, [x if x > 0 else 0.1 for x in l1_misses_onecopy], marker='s', linewidth=2, 
         markersize=8, label='One-Copy', color='#3498db')
ax1.plot(message_sizes_kb, [x if x > 0 else 0.1 for x in l1_misses_zerocopy], marker='^', linewidth=2, 
         markersize=8, label='Zero-Copy', color='#2ecc71')

ax1.set_xlabel('Message Size (KB)', fontsize=12, fontweight='bold')
ax1.set_ylabel('L1 Cache Misses (Log Scale)', fontsize=12, fontweight='bold')
ax1.set_title('L1 Data Cache Misses vs Message Size', fontsize=12, fontweight='bold')
ax1.legend(loc='upper left', fontsize=10)
ax1.grid(True, alpha=0.3, linestyle='--')
ax1.set_xscale('log', base=2)
ax1.set_yscale('log')

# note removed

# Plot LLC (Last Level Cache) Misses
ax2.plot(message_sizes_kb, [x if x > 0 else 0.1 for x in llc_misses_twocopy], marker='o', linewidth=2, 
         markersize=8, label='Two-Copy', color='#e74c3c')
ax2.plot(message_sizes_kb, [x if x > 0 else 0.1 for x in llc_misses_onecopy], marker='s', linewidth=2, 
         markersize=8, label='One-Copy', color='#3498db')
ax2.plot(message_sizes_kb, [x if x > 0 else 0.1 for x in llc_misses_zerocopy], marker='^', linewidth=2, 
         markersize=8, label='Zero-Copy', color='#2ecc71')

ax2.set_xlabel('Message Size (KB)', fontsize=12, fontweight='bold')
ax2.set_ylabel('LLC Misses (Log Scale)', fontsize=12, fontweight='bold')
ax2.set_title('Last Level Cache Misses vs Message Size', fontsize=12, fontweight='bold')
ax2.legend(loc='upper left', fontsize=10)
ax2.grid(True, alpha=0.3, linestyle='--')
ax2.set_xscale('log', base=2)
ax2.set_yscale('log')

# note removed




# Add overall title
fig.suptitle('Cache Performance Analysis - MT25044 GRS PA02', 
             fontsize=14, fontweight='bold', y=1.02)

# Add system configuration annotation
config_text = 'System: Linux x86_64 | Threads: 4 | Duration: 5s per test'
fig.text(0.5, -0.02, config_text, ha='center', fontsize=9,
         bbox=dict(boxstyle='round', facecolor='wheat', alpha=0.5))

# Tight layout
plt.tight_layout()

# Save plot
plt.savefig('MT25044_PartD_CacheMisses_Plot.png', dpi=300, bbox_inches='tight')
print("Plot saved as: MT25044_PartD_CacheMisses_Plot.png")

# plt.show()
