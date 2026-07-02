#!/usr/bin/env python3
#----------------------------------------------------------------
#
#  4190.307 Operating Systems (Spring 2026)
#
#  Project #3: CPU Hotplugging
#
#  April 9, 2026
#
#  Jin-Soo Kim (jinsoo.kim@snu.ac.kr)
#  Systems Software & Architecture Laboratory
#  Dept. of Computer Science and Engineering
#  Seoul National University
#
#----------------------------------------------------------------

import sys
import numpy as np
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.colors import ListedColormap

MAXCPU = 4
cpuset = list(range(MAXCPU))

def draw(file, figfile):
    data = { c:[] for c in cpuset }
    ovdata = { c:[] for c in cpuset }
    pidset = set()
    lineno = 0

    t = [0] * MAXCPU;
    p = [0] * MAXCPU;

    with open(file) as f:
        for line in f:
            lineno += 1
            line = line.strip().replace('$', '')
            if line:
                w = line.split()

                if (not w[0].isnumeric()):
                    continue;
                if (w[1].isalpha()):
                        continue;

                time = int(w[0])/1000000.0
                pid = int(w[1])
                action = w[2]
                cpu = int(w[4])
                if (pid < 3):       # ignore init, sh
                    continue

                if action == 'starts':
                    t[cpu] = time
                    p[cpu] = pid
                elif action == 'ends':
                    if (pid == p[cpu]) and (t[cpu] < time):
                        # make the short interval visible
                        if (time - t[cpu] < 0.01):
                            time = t[cpu] + 0.01
                        data[cpu].append((t[cpu], time, pid))
                        pidset.add(pid)
                else:
                    print(f'Unknown string "{action}" in line {lineno}')
                    sys.exit(0)

    if (not data):
        print('No valid log data in xv6.log')
        sys.exit(0)

    mintime = min(data[cpu][0][0] for cpu in cpuset)
    maxtime = max(data[cpu][-1][1] for cpu in cpuset)
    if (maxtime - mintime < 5.0):
        maxtime = mintime + 5.0
    fig, axs = plt.subplots(MAXCPU, 1, figsize=(20, MAXCPU*1.5), sharex=False, squeeze=False)
    plt.subplots_adjust(left=0.1, right=0.9, top=0.9, bottom=0.1, wspace=0.5, hspace=0.2)
    axs = axs[:, 0]
    ylabels = [ "Hart "+str(cpu) for cpu in cpuset]
    cmap = plt.cm.tab10
    colors = [cmap(i / len(pidset)) for i in range(len(pidset))]

    pruntime = {}
    for i in cpuset:
        axs[i].set_xlim(left=int(mintime), right=int(maxtime)+1)
        axs[i].set_xticks(list(range(int(mintime), int(maxtime)+1, 5)))
        axs[i].tick_params(axis='x', which='minor', bottom=True, direction='out', length=2)

        axs[i].spines['top'].set_visible(False)
        axs[i].spines['left'].set_visible(False)
        axs[i].spines['right'].set_visible(False)

        axs[i].set_ylim(bottom=0, top=1.2)
        axs[i].set_yticks([])
        axs[i].set_ylabel(ylabels[i])
        axs[i].minorticks_on()

        # data = { hart:[(start, end, pid), ...], ... }
        for x, pid in enumerate(sorted(pidset)):
            for entry in data[i]:
                if entry[2] == pid:
                    axs[i].barh(0, entry[1]-entry[0], left=entry[0], height=1, color=colors[x])

    legend_handles = [
            Line2D([0],[0], marker='s', linestyle='', markersize=10,
                color=colors[x], label=f'PID {pid}') for x, pid in enumerate(sorted(pidset)) ]
    fig.subplots_adjust(left=0.15) 
    axs[MAXCPU-1].legend(handles =legend_handles, title='PIDs', loc='center left', 
            ncol=1 if len(pidset) < 20 else 2, 
            bbox_to_anchor=(-0.18, 2.5), borderaxespad=0., frameon=True)
    plt.xlabel('Ticks')
    plt.savefig(figfile, format='png')
    plt.close()


if __name__=="__main__":
    if(len(sys.argv) > 3):
        print("usage : ./graph.py xv6.log graph.png")
    data = sys.argv[1] if len(sys.argv) > 1 else 'xv6.log'
    fig = sys.argv[2] if len(sys.argv) > 2 else 'graph.png'
    draw(data, fig)
    print("graph saved in the '%s' file" % fig);
