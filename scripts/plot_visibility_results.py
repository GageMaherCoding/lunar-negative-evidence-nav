#!/usr/bin/env python3
"""Build the README figure directly from the two recorded visibility studies."""
import argparse
import json
from pathlib import Path
import matplotlib.pyplot as plt

STUDIES=(
    ("Highland / Reiner","visibility-aware-fusion",24),
    ("March 17 Impact","second-geographic-visibility",16),
)
CONDITIONS=(("original","Original"),("noise","Added noise"),("occlusion","Blocked middle third"))
VARIANTS=(("ordinary","Ordinary fusion","#9da8b6"),("adapted","Visibility-aware + adapted detector","#157b87"))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("results",type=Path);p.add_argument("output",type=Path)
    a=p.parse_args()
    bg="#f8fafc";ink="#243442"
    fig,axes=plt.subplots(1,2,figsize=(10.6,5.2),sharey=True)
    fig.patch.set_facecolor(bg)
    for ax,(title,folder,n) in zip(axes,STUDIES,strict=True):
        summary=json.loads((a.results/folder/"visibility-summary.json").read_text())
        ax.set_facecolor(bg)
        for i,(v,label,color) in enumerate(VARIANTS):
            counts=[summary[c][v]["methods"]["gated_positive"]["joint_success"] for c,_ in CONDITIONS]
            bars=ax.bar([j+(i-.5)*.40 for j in range(3)],[100*x/n for x in counts],width=.34,color=color,label=label,zorder=3)
            ax.bar_label(bars,labels=[f"{x}/{n}" for x in counts],padding=3,color=ink,fontsize=10,fontweight="bold")
        ax.set_xticks(range(3),[label.replace("Blocked middle third","Middle third\nblocked") for _,label in CONDITIONS])
        ax.set_ylim(0,110)
        ax.set_yticks([0,25,50,75,100],["0%","25%","50%","75%","100%"])
        ax.set_title(f"{title} · {n} camera poses",fontsize=12,fontweight="bold",color=ink,pad=12)
        ax.spines[["top","right","left"]].set_visible(False)
        ax.spines["bottom"].set_color("#b8c3cb")
        ax.tick_params(length=0,colors=ink,labelsize=10)
        ax.grid(axis="y",color="#dbe2e8",linewidth=.8,zorder=0)
    axes[0].set_ylabel("Correct camera pose",color=ink)
    handles,labels=axes[0].get_legend_handles_labels()
    fig.legend(handles,labels,loc="lower center",bbox_to_anchor=(.5,.07),ncol=2,frameon=False,fontsize=10)
    fig.suptitle("Ignoring unusable image regions improves navigation under camera damage",fontsize=15,fontweight="bold",color=ink,y=.97)
    fig.text(.5,.02,"Same underlying poses repeated under each condition; results are not independent spacecraft trajectories.",ha="center",color="#536372",fontsize=9)
    fig.subplots_adjust(left=.095,right=.98,bottom=.22,top=.79,wspace=.12)
    fig.savefig(a.output,dpi=170,facecolor=bg,bbox_inches="tight")
    plt.close(fig)


if __name__=="__main__":
    main()
