#!/usr/bin/env python3
"""Plot the measured pooled spatial-mask comparison with equal denominators."""
import argparse
import json
from pathlib import Path
import matplotlib.pyplot as plt

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("summary",type=Path);p.add_argument("output",type=Path)
    a=p.parse_args()
    rows=json.loads(a.summary.read_text())["pooled"]["conditions"]
    conditions=("original","interior","double_noise")
    variants=(("column","Previous column-based method","#a2aeb9"),
              ("spatial","Spatial mask, same detector","#83aab8"),
              ("adapted","Spatial mask, adapted detector","#157b87"))
    bg="#f8fafc";ink="#243442"
    fig,ax=plt.subplots(figsize=(9.6,5.2))
    fig.patch.set_facecolor(bg);ax.set_facecolor(bg)
    for i,(v,label,color) in enumerate(variants):
        values=[rows[c][v]["gated_positive"]["joint_success"] for c in conditions]
        trials=[rows[c][v]["gated_positive"]["trials"] for c in conditions]
        if any(n!=40 for n in trials):raise ValueError("Expected 40 poses per group")
        bars=ax.bar([j+(i-1)*.26 for j in range(3)],[100*x/40 for x in values],color=color,width=.24,label=label,zorder=3)
        ax.bar_label(bars,labels=[f"{x}/40" for x in values],padding=3,color=ink,fontsize=10,fontweight="bold")
    ax.set_xticks(range(3),["Original","Interior rectangle","Two rectangles + noise"])
    ax.set_ylim(0,108);ax.set_yticks([0,25,50,75,100],["0%","25%","50%","75%","100%"])
    ax.set_ylabel("Correct camera pose",color=ink)
    ax.spines[["top","right","left"]].set_visible(False);ax.spines["bottom"].set_color("#b8c3cb")
    ax.tick_params(length=0,colors=ink,labelsize=10)
    ax.grid(axis="y",color="#dbe2e8",linewidth=.8,zorder=0)
    handles,labels=ax.get_legend_handles_labels()
    fig.legend(handles,labels,loc="lower center",bbox_to_anchor=(.5,.07),ncol=3,frameon=False,fontsize=9)
    fig.suptitle("Spatial masks recover camera poses under partial image obstruction",fontsize=15,fontweight="bold",color=ink,y=.96)
    fig.text(.5,.02,"40 new generated camera poses over five previously examined lunar tiles; same poses across conditions.",ha="center",color="#536372",fontsize=9)
    fig.subplots_adjust(left=.11,right=.98,bottom=.20,top=.84)
    fig.savefig(a.output,dpi=170,facecolor=bg,bbox_inches="tight")
    plt.close(fig)

if __name__=="__main__":
    main()
