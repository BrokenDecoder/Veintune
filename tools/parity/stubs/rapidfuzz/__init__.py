class fuzz:
    @staticmethod
    def ratio(a,b):
        if a is None or b is None: return 0.0
        if len(a)+len(b)==0: return 100.0
        r=[0]*(len(b)+1)
        for x in a:
            d=0
            for j,y in enumerate(b):
                o=r[j+1]; r[j+1]=d+1 if x==y else max(o,r[j]); d=o
        t=len(a)+len(b); return (1.0-(t-2*r[-1])/t)*100.0
