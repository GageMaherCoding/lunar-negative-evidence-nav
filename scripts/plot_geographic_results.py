#!/usr/bin/env python3
"""Plot measured paired navigation scores, without hiding the negative results."""
import argparse
import json
from pathlib import Path
import matplotlib.pyplot as plt
import numpy as np

METHODS = ("image", "positive_fallback", "all_fallback", "nominal_veto")
LABELS = ("Image only", "Detected craters only", "Including missing craters", "Missing-crater veto")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results",type=Path)
    parser.add_argument("output",type=Path)
    a=parser.parse_args()
    comps=[
        ("First geographic test",a.results/"geographic-alignment/paired-comparison.json"),
        ("Fresh camera poses · same regions",a.results/"geographic-fresh/paired-comparison.json"),
    ]
    fig,axes=plt.subplots(1,2,figsize=(12,4.6),sharey=True)
    fig.patch.set_facecolor("#f7f8fa")
    colors=("#8b9aa8","#216b91")
    for ax,(title,path) in zip(axes,comps):
        rows=json.loads(path.read_text())
        y=np.arange(len(METHODS))
        ax.set_facecolor("#f7f8fa")
        for i,(key,label) in enumerate((("nominal","Nominal map coordinates"),("corrected","Aligned crater catalog"))):
            values=[rows[m][key] for m in METHODS]
            bars=ax.barh(y+(i-.5)*.31,values,height=.29,color=colors[i],label=label)
            ax.bar_label(bars,labels=[f"{v}/24" for v in values],padding=3,fontsize=9,color="#253747")
        ax.set_yticks(y,LABELS)
        ax.set_xlim(0,26)
        ax.set_xticks([0,6,12,18,24])
        ax.set_title(title,fontsize=12,fontweight="semibold",color="#253747")
        ax.set_xlabel("Correct position, rotation and scale")
        ax.grid(axis="x",alpha=.2)
        ax.set_axisbelow(True)
        ax.spines[["top","right","left"]].set_visible(False)
        ax.tick_params(left=False,labelsize=9)
    axes[0].invert_yaxis()
    handles,labels=axes[0].get_legend_handles_labels()
    fig.legend(handles,labels,loc="lower center",ncol=2,frameon=False,bbox_to_anchor=(.5,.02))
    fig.suptitle("Map alignment recovered crater-based navigation",fontweight="bold",fontsize=17,color="#253747",y=.97)
    fig.subplots_adjust(left=.22,right=.98,top=.84,bottom=.18,wspace=.13)
    fig.savefig(a.output,dpi=170,bbox_inches="tight",facecolor=fig.get_facecolor())
    plt.close(fig)


if __name__=="__main__":
    main()
