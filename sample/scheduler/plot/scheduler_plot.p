# Gnuplot script file for plotting data in file "scheduler_plot.dat"

# This file is called   scheduler_plot.p
Evolutionary
# to use issue: "gnuplot scheduler_plot.p" and "ggv scheduler_plot.ps"

set title "Evolutive Scheduler Results (Parts/Machines)"

set ylabel "Occurence"

set xlabel "Time"

plot    "scheduler_plot.dat" using 1:2 title 'LOST_PARTS' \

        with lines , \

        "scheduler_plot.dat" using 1:3 title 'DELIVERED_PARTS' \

        with lines , \

        "scheduler_plot.dat" using 1:4 title 'INVALID_STEP' \

        with points

# save as postscript file

set out 'scheduler_plot.ps'

set size 1.0, 0.4

set terminal postscript portrait enhanced mono;# lw 2 "Helvetica" 14

replot

set terminal x11

set size 1,1
