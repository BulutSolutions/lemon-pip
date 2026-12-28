#include "pip_text.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#ifndef PIP_TEXT_SECOND
#include "pip_text_model.h"
#define SURE .9f
#define SURE_WORD .97f
#define SURE_ORDER .9f
#define LEAN 0.f
#endif

#define LEN(x) ((int)(sizeof(x) / sizeof((x)[0])))
#define N 48
#ifndef H
#define H 128
#endif
#define TAGS 67
#define EQ(a,b) (!strcmp((a),(b)))
#define IN(a,...) among(a, (const char *[]){__VA_ARGS__,NULL})

typedef const char *Word;
typedef struct { int id, start, end; bool article; } Part;
typedef union { float hidden[H], logits[TAGS]; } Row;

static struct {
    char buf[512];
    Word words[N+2];
    union {
        struct {
            Part parts[N];
            Row rows[N];
            float pooled[4*H], h[2*H], gates[3*H];
            uint8_t parent[N][TAGS];
        } net;
        Word grammar[N+4];
    };
} scratch;

#define net scratch.net
_Static_assert(sizeof scratch <= 49000, "scratch budget");
_Static_assert(LEN(intents)==PIP_INTENTS, "intent catalog");
_Static_assert(LEN(bio_bias)==TAGS, "BIO catalog");

static bool among(Word s, const Word *list) {
    while (*list) if (EQ(s,*list++)) return true;
    return false;
}
static bool phrase(Word *w, int n, Word s) {
    for (int i=0;i<n;i++) {
        size_t len=strlen(w[i]);
        if (strncmp(s,w[i],len)) return false;
        s+=len;
        if (i+1<n && *s++!=' ') return false;
    }
    return !*s;
}
static bool contains(Word *w, int n, Word s) {
    for (int i=0;i<n;i++) if (EQ(w[i],s)) return true;
    return false;
}
static int split(const char *s, bool lower) {
    int n=0, j=0;
    bool space=true;
    while (*s) {
        unsigned char c=(unsigned char)*s++;
        if (c==' ' || (c>=9 && c<=13) || (c>=28 && c<=31)) {
            if (!space) scratch.buf[j++]=0;
            space=true;
            continue;
        }
        if (j>=511 || (space && n==N)) return -1;
        if (space) scratch.words[n++]=scratch.buf+j;
        space=false;
        if (lower && c>='A' && c<='Z') c+='a'-'A';
        if (lower && c==0xe2 && (unsigned char)s[0]==0x80 && (unsigned char)s[1]==0x99) {
            c='\'';
            s+=2;
        }
        scratch.buf[j++]=(char)c;
    }
    if (!space) scratch.buf[j]=0;
    scratch.words[n]="";
    return n;
}
static int lookup(Word w) {
    int lo=0, hi=LEN(lexicon);
    while (lo<hi) {
        int m=(lo+hi)/2, d=strcmp(w,lexicon[m].word);
        if (!d) return lexicon[m].id;
        if (d<0) hi=m;
        else lo=m+1;
    }
    return -1;
}
static int token(Word w) {
    char buf[32];
    int j=0;
    for (;*w;w++) if (*w!='\'') {
        if (j==31) return 1;
        buf[j++]=*w;
    }
    buf[j]=0;
    int id=lookup(buf);
    return id<0?-id:id;
}

// One Levenshtein row is enough for the small set of repair keys.
static int distance_to(Word a, Word b) {
    int row[24], n=(int)strlen(b);
    if (n>=LEN(row)) return 3;
    for (int j=0;j<=n;j++) row[j]=j;
    while (*a) {
        int prev=row[0]++;
        for (int j=1;j<=n;j++) {
            int d=prev+(*a!=b[j-1]);
            prev=row[j];
            if (d>prev+1) d=prev+1;
            if (d>row[j-1]+1) d=row[j-1]+1;
            row[j]=d;
        }
        a++;
    }
    return row[n];
}
static Word spell(Word w) {
    int len=(int)strlen(w);
    if (len<5 || lookup(w)>0) return w;
    int best=len<7?1:2;
    Word winner=w;
    bool tie=false;
    for (int i=0;i<LEN(keys);i++) {
        Word k=keys[i];
        int diff=len-(int)strlen(k);
        if (*w!=*k || diff>best || diff< -best) continue;
        int d=distance_to(w,k);
        if (d<best || (d==best && winner==w)) {
            best=d;
            winner=k;
            tie=false;
        } else if (d==best) tie=true;
    }
    return tie?w:winner;
}
static int small(Word w) {
    static const Word nums[]={
        "zero","one","two","three","four","five","six","seven","eight","nine",
        "ten","eleven","twelve","thirteen","fourteen","fifteen","sixteen","seventeen","eighteen","nineteen",
        "twenty","thirty","forty","fifty","sixty","seventy","eighty","ninety"
    };
    for (int i=0;i<LEN(nums);i++) if (EQ(nums[i],w)) return i<20?i:(i-18)*10;
    return -1;
}
static bool digit(int x) { return x>=1 && x<=9; }
static bool hundred(Word *w, int n, int i) {
    if (!i || i+2>=n || !digit(small(w[i])) || !IN(w[i-1],"for","to","timer")) return false;
    int v=small(w[i+1]);
    int j=i+2+(v>=20 && digit(small(w[i+2])));
    return v>=10 && j<n && IN(w[j],"second","seconds");
}
int pip_text_repair(const char *heard, char *out, int cap) {
    if (!out || cap<=0) return -1;
    out[0]=0;
    Word *w=scratch.words;
    int n=split(heard?heard:"",false), first=N, last=0, at=0;
    if (n<0) return -1;
    for (int i=0;i<n;i++) w[i]=spell(w[i]);
    for (int i=0;i+3<n;i++) {
        if (IN(w[i],"set","start") && IN(w[i+1],"a","an","the","my","timer","alarm")) {
            if (first==N) first=i;
            last=i;
        }
    }
    int begin=0;
    if (first<=2 && last>first && contains(w+last,n-last,"for")) begin=last;
    for (int i=begin;i<n;i++) {
        Word extra=hundred(w+begin,n-begin,i-begin)?" hundred and":"";
        int len=snprintf(out+at,cap-at,"%s%s%s",at?" ":"",w[i],extra);
        if (len<0 || len>=cap-at) return -1;
        at+=len;
    }
    return at;
}

static int number(Word *w, int n, bool big) {
    if (n<1 || n>5) return -1;
    int x=small(w[0]), base=0;
    if (n>=2 && EQ(w[1],"hundred") && (EQ(w[0],"a") || x==1 || (big && digit(x)))) {
        base=x<1?100:x*100;
        if (n==2) return base;
        w+=2;
        n-=2;
        if (EQ(*w,"and")) { w++; n--; }
        if (!n) return -1;
        x=small(*w);
    }
    if (x<0) return -1;
    if (n==1) return base+x;
    int y=small(w[1]);
    return n==2 && x>=20 && digit(y)?base+x+y:-1;
}
static int consume(Word *w, int n, int *i, bool big) {
    for (int k=n-*i>5?5:n-*i;k>0;k--) {
        int v=number(w+*i,k,big);
        if (v>=0) { *i+=k; return v; }
    }
    return -1;
}
static int unit(Word w) {
    if (IN(w,"hour","hours")) return 3600;
    if (IN(w,"minute","minutes")) return 60;
    if (IN(w,"second","seconds")) return 1;
    return 0;
}

// Zero denotes a well-formed but out-of-range duration.
static int duration(Word *w, int n) {
    if (!n) return -1;
    if (n==1 && IN(*w,"hour","minute","second")) return unit(*w);
    float pending=-1, total=0;
    int last=0;
    for (int i=0;i<n;) {
        Word s=w[i];
        int u=unit(s);
        if (u) {
            float value=pending*u;
            if (pending<0 || (last && u>=last) || value!=floorf(value)) return -1;
            last=u;
            total+=value;
            pending=-1;
        } else if (EQ(s,"half")) pending=pending<0?.5f:pending+.5f;
        else if (IN(s,"quarter","quarters")) pending=pending<0?.25f:pending*.25f;
        else if (EQ(s,"couple")) pending=2;
        else if (!IN(s,"and","of")) {
            int v=consume(w,n,&i,true);
            if (v>=0) {
                if (pending>=0) return -1;
                pending=v;
                continue;
            }
            if (!IN(s,"a","an") || i+1==n) return -1;
            if (unit(w[i+1])) {
                if (pending<0) pending=1;
            } else if (!IN(w[i+1],"half","quarter","quarters","couple")) return -1;
        }
        i++;
    }
    if (pending>=0) {
        if (!last && pending>0 && pending<1) return -1;
        if (last && pending<1) {
            if (pending*last!=floorf(pending*last)) return -1;
            total+=pending*last;
        } else {
            if (last==1) return -1;
            total+=nearbyintf(pending*(last==60?1:60));
        }
    }
    return total>=1 && total<=86399?(int)total:0;
}

static bool clock_time(pip_command_t *c, Word *w, int n) {
    Word t[N+1];
    int k=0, m=0, h, ap=0, noon=0, i=0;
    bool oclock=false;
    c->day=PIP_UNSPECIFIED;
    for (int j=0;j<n;j++) {
        Word s=w[j];
        if (IN(s,"today","today's","todays")) c->day=PIP_TODAY;
        else if (IN(s,"tomorrow","tomorrow's","tomorrows")) c->day=PIP_TOMORROW;
        else t[k++]=s;
    }
    n=k;
    k=0;
    for (int j=0;j<n;j++) {
        Word s=t[j];
        int a=0;
        if (IN(s,"a","p") && j+1<n && EQ(t[j+1],"m")) {
            a=EQ(s,"a")?1:2;
            j++;
        } else if (IN(s,"am","morning","midnight")) a=1;
        else if (IN(s,"pm","afternoon","evening","tonight","night","noon")) a=2;
        else if (IN(s,"oclock","o'clock")) oclock=true;
        else if (!IN(s,"at","in","the","on","hour","hours")) t[k++]=s;
        if (a && ap && ap!=a) return false;
        if (a) ap=a;
        if (IN(s,"noon","midnight")) noon=a;
    }
    if (noon) {
        n=k;
        k=0;
        for (int j=0;j<n;j++) if (!EQ(t[j],"twelve")) t[k++]=t[j];
        t[k++]="twelve";
    }
    if (!k) return false;
    t[k]="";
    if (IN(t[0],"oh","zero")) {
        i=1;
        h=consume(t,k,&i,false);
        if (!digit(h) || ap==2) return false;
        ap=1;
        if (i+1==k && EQ(t[i],"hundred")) i++;
    } else {
        if (EQ(t[0],"a") && EQ(t[1],"quarter")) i++;
        bool half=EQ(t[i],"half"), quarter=EQ(t[i],"quarter");
        int v;
        if (half || quarter) { i++; v=half?30:15; }
        else v=consume(t,k,&i,false);
        if (v<1) return false;
        if (IN(t[i],"past","to")) {
            bool to=EQ(t[i],"to");
            i++;
            h=consume(t,k,&i,false);
            if (i!=k || h<1 || h>12 || v>30 || (half && to)) return false;
            if (to && h==12 && ap) ap=3-ap;
            if (to) h=h==1?12:h-1;
            m=to?60-v:v;
        } else {
            if (half || quarter || (oclock && (i!=k || v>12))) return false;
            if (EQ(t[i],"hundred")) {
                if (++i!=k || v<12 || v>23 || (ap && (v!=12 || ap!=2))) return false;
                ap=2;
                if (v>12) v-=12;
            }
            if (v>23 || (v>12 && ap)) return false;
            h=v;
            if (v>12) { h-=12; ap=2; }
        }
    }
    if (i<k) {
        bool oh=EQ(t[i],"oh");
        i+=oh;
        m=consume(t,k,&i,false);
        if (i!=k || m<0 || m>(oh?9:59)) return false;
    }
    c->hour=h;
    c->minute=m;
    c->meridiem=(int8_t)ap;
    return true;
}

// Keep forward states until the reverse pass reaches them. BIO emissions
// reuse their storage, so only one hidden sequence is live.
static float dot(const weight_t *w, const float *x, int n) {
    float a=0,b=0,c=0,d=0;
    for (int i=0;i<n;i+=4) {
        a+=w[i]*x[i];
        b+=w[i+1]*x[i+1];
        c+=w[i+2]*x[i+2];
        d+=w[i+3]*x[i+3];
    }
    return (a+b)+(c+d);
}
static float sigmoid(float x) { return 1.f/(1.f+expf(-x)); }

static void encode(int n, bool reverse) {
    const weight_t *wi=reverse?bw_ih:fw_ih, *wh=reverse?bw_hh:fw_hh;
    const float *bi=reverse?bw_ih_bias:fw_ih_bias, *bh=reverse?bw_hh_bias:fw_hh_bias;
    const float *si=reverse?bw_ih_scale:fw_ih_scale, *sh=reverse?bw_hh_scale:fw_hh_scale;
    int offset=reverse?H:0;
    float *h=net.h+offset, *g=net.gates;
    memset(h,0,H*sizeof(float));
    for (int step=0;step<n;step++) {
        int i=reverse?n-1-step:step, id=net.parts[i].id;
        float x[64];
        for (int j=0;j<64;j++) x[j]=embedding[id*64+j]*embedding_scale[id];
        for (int j=0;j<3*H;j++) {
            float in=bi[j]+si[j]*dot(wi+j*64,x,64);
            float rec=bh[j]+sh[j]*dot(wh+j*H,h,H);
            g[j]=j<2*H?sigmoid(in+rec):tanhf(in+g[j-2*H]*rec);
        }
        for (int j=0;j<H;j++) {
            h[j]=g[j+2*H]+g[j+H]*(h[j]-g[j+2*H]);
            net.pooled[offset+j]+=h[j];
            float *peak=net.pooled+2*H+offset+j;
            if (!step || h[j]>*peak) *peak=h[j];
        }
        if (!reverse) memcpy(net.rows[i].hidden,h,H*sizeof(float));
        else {
            memcpy(net.h,net.rows[i].hidden,H*sizeof(float));
            for (int j=0;j<TAGS;j++)
                net.rows[i].logits[j]=bio_bias[j]+bio_scale[j]*dot(bio+j*2*H,net.h,2*H);
        }
    }
}
static int maximum(const float *x, int n) {
    int best=0;
    for (int i=1;i<n;i++) if (x[i]>x[best]) best=i;
    return best;
}
static float log_prob(const float *x, int n, int choice) {
    float peak=x[maximum(x,n)], sum=0;
    for (int j=0;j<n;j++) sum+=expf(x[j]-peak);
    return x[choice]-peak-logf(sum);
}
typedef struct {
    int outcome, count, intent[2];
    uint8_t tags[N];
    bool confident;
    float score, command;
} Prediction;

static void viterbi(Prediction *p, int n) {
    float scores[TAGS], next[TAGS];
    for (int i=0;i<n;i++) {
        int best=i?maximum(scores,TAGS):0;
        for (int t=0;t<TAGS;t++) {
            int prev=best;
            if (t && !(t&1)) prev=i && scores[t]>scores[t-1]?t:t-1;
            net.parent[i][t]=(uint8_t)prev;
            float old=i?scores[prev]:0;
            if (!i && t && !(t&1)) old=-INFINITY;
            next[t]=net.rows[i].logits[t]+old;
        }
        memcpy(scores,next,sizeof scores);
    }
    int tag=maximum(scores,TAGS);
    for (int i=n-1;i>=0;i--) {
        float lp=log_prob(net.rows[i].logits,TAGS,tag);
        p->score+=lp;
        if (tag && lp<logf(SURE_WORD)) p->confident=false;
        Part a=net.parts[i];
        for (int j=a.start;j<a.end;j++) p->tags[j]=(uint8_t)tag;
        tag=net.parent[i][tag];
    }
    for (int i=0;i<n;i++) {
        Part a=net.parts[i];
        int t=p->tags[a.start];
        if (!(t&1)) continue;
        if (a.article) p->tags[a.start-1]=(uint8_t)t;
        for (int j=a.start+!a.article;j<a.end;j++) p->tags[j]=(uint8_t)(t+1);
    }
}
static Prediction predict(Word *w, int n, bool shorter) {
    int m=0;
    for (int i=0;i<n;) {
        int end=i;
        if (i+1<n && EQ(w[i+1],"hundred") && (!i || small(w[i-1])<0) &&
            consume(w,n,&end,true)>=100 && end<n && IN(w[end],"minute","minutes","second","seconds")) {
            bool article=EQ(w[i],"a") && w[end][strlen(w[end])-1]!='s' &&
                (!i || !IN(w[i-1],"a","an","the","my","your","our","this","that"));
            if (article) {
                net.parts[m++]=(Part){token("a"),i,i+1,false};
                i++;
            }
            Word sub=i && EQ(w[i-1],"an")?"eighty":"thirty";
            net.parts[m++]=(Part){token(sub),i,end,article};
            i=end;
        } else {
            Word s=shorter && EQ(w[i],"shorter")?"longer":w[i];
            net.parts[m++]=(Part){token(s),i,i+1,false};
            i++;
        }
    }
    memset(net.pooled,0,sizeof net.pooled);
    encode(m,false);
    encode(m,true);
    for (int j=0;j<2*H;j++) net.pooled[j]/=m;
    Prediction p={.confident=true};
    const int sizes[]={3,2,32,32};
    int *heads[]={&p.outcome,&p.count,&p.intent[0],&p.intent[1]};
    int offset=0;
    for (int a=0;a<LEN(sizes);a++) {
        int k=sizes[a];
        if (a && (p.outcome || (a==3 && !p.count))) break;
        float logits[32];
        for (int j=0;j<k;j++) {
            int r=offset+j;
            logits[j]=heads_bias[r]+heads_weight_scale[r]*dot(heads_weight+r*4*H,net.pooled,4*H);
        }
        if (!a) logits[0]+=LEAN;
#ifdef PIP_TEXT_SECOND
        if (a==2) for (int j=0;j<k;j++) if (never>>j&1) logits[j]-=50.f;
#endif
        int win=maximum(logits,k);
        float lp=log_prob(logits,k,win);
        *heads[a]=win;
        if (!a) p.command=expf(log_prob(logits,k,0));
#ifdef PIP_TEXT_SECOND
        if (!a) order_like=p.command;
#endif
        if (lp<logf(a?SURE:SURE_ORDER)) p.confident=false;
        p.score+=lp;
        offset+=k;
    }
    if (!p.outcome) {
        p.count++;
        viterbi(&p,m);
        p.score/=(m+2+p.count);
        if (shorter && p.count==1 && p.intent[0]==PIP_TIMER_ADD) p.intent[0]=PIP_TIMER_SUBTRACT;
    }
    return p;
}

enum { DUR, NUM, TIME, TARGET, NAME, FROM, WORK, BRK, LONG, ROUNDS, VDUR, SLOTS };
static unsigned fields(int intent) {
    if (intent==PIP_TIMER_START) return (1u<<DUR)|(1u<<NAME);
    if (intent>=PIP_TIMER_SET && intent<=PIP_TIMER_QUERY_PAUSED)
        return (1u<<TARGET) | (intent<=PIP_TIMER_SUBTRACT?1u<<DUR:0);
    if (intent==PIP_COUNTUP_START) return 1u<<FROM;
    if (intent>=PIP_ALARM_SET && intent<=PIP_ALARM_QUERY) return 1u<<TIME;
    if (intent==PIP_ALARM_SNOOZE) return 1u<<DUR;
    if (intent==PIP_POMODORO_START) return (1u<<WORK)|(1u<<BRK)|(1u<<LONG)|(1u<<ROUNDS);
    return 0;
}
static int required(int intent) {
    if (intent>=PIP_TIMER_START && intent<=PIP_TIMER_SUBTRACT) return DUR;
    if (intent==PIP_COUNTUP_START) return FROM;
    if (intent==PIP_ALARM_SET) return TIME;
    return -1;
}
static pip_command_t command(int intent) {
    return (pip_command_t){.intent=intent, .duration_s=-1,.from_s=-1,.work_s=-1,
        .short_break_s=-1,.long_break_s=-1,.rounds=-1,.hour=-1,.minute=-1,
        .target=fields(intent)&(1u<<TARGET)?PIP_IMPLICIT:PIP_NONE};
}
static pip_result_t clarify(int intent, int missing) {
    return (pip_result_t){.outcome=PIP_CLARIFY,.intent=intent,.missing=missing};
}
static pip_result_t single(pip_command_t c) {
    return (pip_result_t){.outcome=PIP_COMMAND,.count=1,.commands={c},.intent=PIP_NO_INTENT};
}
static bool letters(Word s) {
    return s[strspn(s,"abcdefghijklmnopqrstuvwxyz'")]==0;
}
static bool name_value(pip_command_t *c, Word *w, int n) {
    if (n && IN(*w,"a","an","the","my")) { w++; n--; }
    if (n<1 || n>3 || IN(*w,"a","an","the","my")) return false;
    size_t used=0;
    for (int i=0;i<n;i++) {
        size_t len=strlen(w[i]);
        if (!letters(w[i]) || len==strspn(w[i],"'") || used+len+!!i>=sizeof c->name) return false;
        if (i) c->name[used++]=' ';
        memcpy(c->name+used,w[i],len);
        used+=len;
    }
    c->name[used]=0;
    return true;
}
static bool target_value(pip_command_t *c, Word *w, int n) {
    if (phrase(w,n,"all timers") || phrase(w,n,"all the timers") ||
        phrase(w,n,"every timer") || phrase(w,n,"all of them")) c->target=PIP_ALL;
    else if (phrase(w,n,"it") || phrase(w,n,"timer") ||
             phrase(w,n,"the timer") || phrase(w,n,"my timer")) c->target=PIP_IMPLICIT;
    else {
        if (!n || !EQ(w[n-1],"timer") || !name_value(c,w,n-1)) return false;
        c->target=PIP_NAME;
    }
    return true;
}
static bool round_unit(Word s) { return IN(s,"round","rounds","cycle","cycles","session","sessions"); }
static bool slot(pip_command_t *c, int kind, Word *w, int n) {
    if (kind==TARGET) return target_value(c,w,n);
    if (kind==NAME) {
        if (c->intent!=PIP_TIMER_START) c->target=PIP_NAME;
        return name_value(c,w,n);
    }
    if (kind==TIME) return clock_time(c,w,n);
    if (kind==ROUNDS) {
        if (n && round_unit(w[n-1])) n--;
        c->rounds=number(w,n,false);
        return c->rounds>0;
    }
    int v=kind==NUM?number(w,n,true)*60:duration(w,n);
    if (v<1 || v>86399) return false;
    switch (kind) {
    case DUR: case NUM: c->duration_s=v; break;
    case FROM: c->from_s=v; break;
    case WORK: c->work_s=v; break;
    case BRK: c->short_break_s=v; break;
    case LONG: c->long_break_s=v; break;
    default: return false;
    }
    return true;
}
typedef struct { int start,end,kind; } Span;
static pip_result_t decode(Word *w, int n, const Prediction *p) {
    pip_result_t r={.outcome=PIP_COMMAND,.count=p->count,.intent=PIP_NO_INTENT};
    Span winners[2][SLOTS]={0};
    for (int i=0;i<p->count;i++) r.commands[i]=command(p->intent[i]);
    for (int i=0;i<n;) {
        int t=p->tags[i++];
        if (!t) continue;
        int start=i-1, owner=(t-1)/(2*SLOTS), kind=((t-1)/2)%SLOTS;
        if (!(t&1) || (!!owner)!=(p->count==2)) return (pip_result_t){0};
        int idx=owner==2, field=kind==NUM?DUR:kind;
        if (kind==NAME && p->intent[idx]!=PIP_TIMER_START) field=TARGET;
        if (!(fields(p->intent[idx])&(1u<<field))) return (pip_result_t){0};
        while (i<n && p->tags[i]==t+1) i++;
        winners[idx][field]=(Span){start,i,kind};
    }
    bool missing=false;
    for (int a=0;a<p->count;a++) for (int j=0;j<SLOTS;j++) {
        Span s=winners[a][j];
        if (s.end) {
            if (!slot(&r.commands[a],s.kind,w+s.start,s.end-s.start)) return (pip_result_t){0};
        } else if (required(p->intent[a])==j) missing=true;
    }
    if (missing && p->count==2) return clarify(PIP_NO_INTENT,PIP_SPLIT);
    return missing?(pip_result_t){0}:r;
}

#ifdef PIP_TEXT_SECOND
// The order is clear but a word around it is marked in a way that does not fit:
// keep what can be read, as long as nothing the order needs is missing or said twice.
static pip_result_t loose(Word *w, int n, const Prediction *p) {
    if (p->count!=1) return (pip_result_t){0};
    int intent=p->intent[0], need=required(intent), found=0;
    pip_result_t r={.outcome=PIP_COMMAND,.count=1,.intent=PIP_NO_INTENT};
    r.commands[0]=command(intent);
    for (int i=0;i<n;) {
        int t=p->tags[i++];
        if (!t || !(t&1) || (t-1)/(2*SLOTS)) continue;
        int start=i-1, kind=((t-1)/2)%SLOTS, field=kind==NUM?DUR:kind;
        while (i<n && p->tags[i]==t+1) i++;
        int end=i;
        if (kind==NAME && intent!=PIP_TIMER_START) continue;
        if (!(fields(intent)&(1u<<field))) continue;
        if (kind==TIME) {
            if (end<n && EQ(w[end],"tonight")) end++;
            else if (end+1<n && IN(w[end],"a","p") && EQ(w[end+1],"m")) end+=2;
            else if (end+2<n && EQ(w[end],"in") && EQ(w[end+1],"the") &&
                     IN(w[end+2],"morning","afternoon","evening")) end+=3;
        }
        pip_command_t kept=r.commands[0];
        if (!slot(&r.commands[0],kind,w+start,end-start)) { r.commands[0]=kept; continue; }
        if (field==need) found++;
    }
    if (need==TIME && !found) for (int e=n;e>2 && !found;e--)
        if (EQ(w[e-1],"m") && IN(w[e-2],"a","p"))
            for (int len=6;len>2 && !found;len--)
                if (e>=len && clock_time(&r.commands[0],w+e-len,len)) found=1;
    return need>=0 && found!=1?(pip_result_t){0}:r;
}
#endif

// The exporter expands the catalog's literal choices. Only captured
// phrases need backtracking, with at most three captures per rule.
typedef struct { Word *w; int n, kind; } Capture;
enum { OPTIONS=SLOTS, AMOUNT, UNIT };
static int capture_kind(Word p, size_t len) {
    static const Word names[]={"duration_s","","time","target","name","from_s","work_s",
        "","","","","options","amount","unit","cancel_target"};
    for (int i=0;i<LEN(names);i++) if (strlen(names[i])==len && !strncmp(p,names[i],len))
        return i==LEN(names)-1?TARGET:i;
    return -1;
}
static bool target_form(Word *w, int n) {
    if (phrase(w,n,"it") || phrase(w,n,"all of them") || phrase(w,n,"all timers") ||
        phrase(w,n,"all the timers") || phrase(w,n,"every timer")) return true;
    if (!n || !EQ(w[n-1],"timer")) return false;
    if (IN(*w,"a","an","the","my")) { w++; n--; }
    if (n>4) return false;
    for (int i=0;i<n-1;i++) if (!letters(w[i])) return false;
    return true;
}
static bool match(Word p, Word *w, int n, Capture *caps, int k) {
    while (*p) {
        if (!n) return false;
        size_t len=strcspn(p," ");
        Word next=p+len+!!p[len];
        if (*p=='$') {
            int kind=capture_kind(p+1,len-1);
            if (kind<0 || k>=3) return false;
            int max=kind==TARGET?5:kind==NAME?3:kind==UNIT?1:n;
            if (max>n) max=n;
            for (int j=1;j<=max;j++) {
                int size=kind==DUR?j:max-j+1;
                if (kind==TARGET && !target_form(w,size)) continue;
                if (kind==UNIT && !unit(*w)) continue;
                if (kind==NAME) {
                    int i=0;
                    while (i<size && letters(w[i])) i++;
                    if (i!=size) continue;
                }
                caps[k]=(Capture){w,size,kind};
                caps[k+1]=(Capture){0};
                if (match(next,w+size,n-size,caps,k+1)) return true;
            }
            return false;
        }
        if (strlen(*w)!=len || strncmp(p,*w,len)) return false;
        w++;
        n--;
        p=next;
    }
    return !n;
}
static bool breaks(pip_command_t *c, Word *w, int n) {
    if (!n || slot(c,WORK,w,n)) return true;
    int field=WORK, from=0;
    for (int i=1;i<n-1;i++) if (EQ(w[i],"and")) {
        if (field==LONG || !slot(c,field,w+from,i-from)) return false;
        field++;
        from=i+1;
    }
    return field!=WORK && slot(c,field,w+from,n-from);
}
static bool options(pip_command_t *c, Word *w, int n) {
    if (!n) return true;
    if (!round_unit(w[n-1])) return breaks(c,w,n);
    for (int j=n>6?n-6:0;j<n-1;j++) {
        pip_command_t tmp=command(PIP_POMODORO_START);
        if (slot(&tmp,ROUNDS,w+j,n-j) && breaks(&tmp,w,j-(j>1 && EQ(w[j-1],"and")))) {
            *c=tmp;
            return true;
        }
    }
    return false;
}
static pip_result_t read_rule(int intent, Capture *caps) {
    pip_command_t c=command(intent);
    int need=required(intent);
    for (int k=0;k<SLOTS;k++) if (fields(intent)&(1u<<k)) {
        int j=0;
        while (caps[j].n && caps[j].kind!=k && !(k==WORK && caps[j].kind==OPTIONS)
               && !(k==DUR && caps[j].kind==AMOUNT)) j++;
        Capture s=caps[j];
        if (!s.n && k!=need) continue;
        if (s.kind==OPTIONS) {
            if (!options(&c,s.w,s.n)) return clarify(intent,PIP_VALUE);
            break;
        }
        Word tmp[N+1];
        if (s.kind==AMOUNT) {
            if (j>=3 || !caps[j+1].n || s.n>N) return (pip_result_t){0};
            memcpy(tmp,s.w,s.n*sizeof(Word));
            tmp[s.n++]=*caps[j+1].w;
            s.w=tmp;
        }
        if (!s.n || !slot(&c,k,s.w,s.n)) {
            int why=k==TARGET || k==NAME?PIP_TARGET:k==TIME?PIP_TIME:k==FROM || k==DUR?PIP_DURATION:PIP_VALUE;
            return clarify(intent,why);
        }
    }
    return single(c);
}
static pip_result_t clause(Word *w, int n, bool bare) {
    if (!n) return (pip_result_t){0};
    if (round_unit(w[n-1]) && contains(w,n,"and") && !contains(w,n,"pomodoro")) {
        pip_command_t c=command(PIP_POMODORO_START);
        return options(&c,w,n)?single(c):clarify(c.intent,PIP_VALUE);
    }
    for (int j=0;j<LEN(rules);j++) {
        Capture caps[4]={0};
        if (!match(rules[j].pattern,w,n,caps,0)) continue;
        pip_result_t r=read_rule(rules[j].intent,caps);
        if (r.outcome==PIP_CLARIFY && r.intent==PIP_TIMER_START && EQ(w[n-1],"timer")) {
            int a=n>2 && IN(*w,"set","start","run");
            pip_command_t c=command(PIP_TIMER_START);
            if (slot(&c,DUR,w+a,n-a-1)) return single(c);
        }
        return r;
    }
    if (phrase(w,n,"start") || phrase(w,n,"go") || phrase(w,n,"go ahead"))
        return clarify(PIP_NO_INTENT,PIP_VALUE);
    if (bare && number(w,n,true)>=0) {
        pip_command_t c=command(PIP_TIMER_START);
        return slot(&c,NUM,w,n)?single(c):clarify(c.intent,PIP_DURATION);
    }
    return (pip_result_t){0};
}
static pip_result_t pair(pip_result_t a, pip_result_t b) {
    if (a.outcome!=PIP_COMMAND || b.outcome!=PIP_COMMAND || b.count!=1)
        return clarify(PIP_NO_INTENT,PIP_SPLIT);
    a.commands[1]=b.commands[0];
    a.count=2;
    return a;
}
static bool watch_verb(Word w) { return IN(w,"start","stop","pause","reset","resume"); }

static pip_result_t parts(Word *w, int n, bool bare) {
    if (n>=5 && EQ(w[n-1],"timer") && unit(w[n-2])) {
        int i=IN(*w,"set","start");
        i+=IN(w[i],"a","an");
        int j=i+1;
        while (j<n-3 && !EQ(w[j],"and")) j++;
        if (j<n-3) {
            int k=j+1;
            k+=k<n-3 && IN(w[k],"a","an");
            Word a[N+1];
            memcpy(a,w+i,(j-i)*sizeof(Word));
            a[j-i]=w[n-2];
            pip_command_t x=command(PIP_TIMER_START), y=x;
            if (slot(&x,DUR,a,j-i+1) && slot(&y,DUR,w+k,n-1-k)) return pair(single(x),single(y));
        }
    }
    if (n>=4 && EQ(w[1],"and") && watch_verb(w[0]) && watch_verb(w[2]) &&
        (phrase(w+3,n-3,"stopwatch") || phrase(w+3,n-3,"the stopwatch"))) {
        Word a[]={w[0],"the","stopwatch"};
        return pair(clause(a,3,false),clause(w+2,n-2,false));
    }
    for (int i=1;i+1<n;i++) if (IN(w[i],"and","then")) {
        int j=i+1;
        if (j+1<n && EQ(w[i],"and") && EQ(w[j],"then")) j++;
        pip_result_t a=clause(w,i,false);
        if (a.outcome==PIP_REJECT) continue;
        Word v[N+2];
        int m=n-j;
        memcpy(v,w+j,m*sizeof(Word));
        if (EQ(w[i],"and") && IN(*w,"stop","cancel","reset","pause") &&
            target_form(w+1,i-1) && target_form(v,m)) {
            memmove(v+1,v,m*sizeof(Word));
            v[0]=*w;
            return pair(a,clause(v,m+1,false));
        }
        if (m>=3 && IN(*v,"another","one") && EQ(v[1],"for")) v[0]="timer";
        else if (m>=4 && phrase(v,3,"another timer for")) {
            m--;
            memmove(v,v+1,m*sizeof(Word));
        }
        if (EQ(w[i-1],"stopwatch") && (m==1 || (m==2 && EQ(v[1],"it"))) && watch_verb(*v)) {
            v[1]="the";
            v[2]="stopwatch";
            m=3;
        }
        pip_result_t b=clause(v,m,false);
        // A further accepted split produces more than two parts.
        for (int k=1;k+1<m;k++) if (IN(v[k],"then","and") && clause(v,k,false).outcome &&
            (EQ(v[k],"then") || EQ(v[k+1],"then") || clause(v+k+1,m-k-1,false).outcome))
            return clarify(PIP_NO_INTENT,PIP_SPLIT);
        if (b.outcome || j!=i+1 || EQ(w[i],"then")) return pair(a,b);
    }
    return clause(w,n,bare);
}

static pip_result_t grammar(Word *words, int count) {
    Word *w=scratch.grammar;
    int n=0;
    for (int i=0;i<count;i++) {
        char *s=(char *)words[i];
        while (*s) {
            s+=strspn(s,",?!;");
            if (!*s) break;
            if (n==N) return (pip_result_t){0};
            w[n++]=s;
            s+=strcspn(s,",?!;");
            if (*s) *s++=0;
        }
    }
    while (n>1) {
        if (IN(*w,"um","uh","er","erm","okay","ok","so","right","hey","please")) { w++; n--; }
        else if (n>2 && IN(*w,"can","could","would") && EQ(w[1],"you")) { w+=2; n-=2; }
        else break;
    }
    while (n>1) {
        if (IN(w[n-1],"please","thanks","now")) n--;
        else if (n>2 && (phrase(w+n-2,2,"thank you") || phrase(w+n-2,2,"for me"))) n-=2;
        else break;
    }
    if (!n) return (pip_result_t){0};
    for (int i=0;i<LEN(rules);i++) {
        if (rules[i].intent!=PIP_GENERIC_CANCEL && rules[i].intent!=PIP_GENERIC_REPEAT) break;
        Capture caps[4]={0};
        if (match(rules[i].pattern,w,n,caps,0)) return single(command(rules[i].intent));
    }
    if (EQ(*w,"no")) return (pip_result_t){0};
    for (int i=0;i<n;i++) if (IN(w[i],"said","told","says","don't","dont","didn't","didnt","never"))
        return (pip_result_t){0};
    if (n>=5 && phrase(w,2,"remind me") && contains(w+3,n-4,"to")) return (pip_result_t){0};
    if (EQ(*w,"not")) {
        for (int i=2;i<n;i++) {
            pip_command_t c=command(PIP_TIMER_START);
            if (slot(&c,DUR,w+1,i-1) && slot(&c,DUR,w+i,n-i)) return single(c);
        }
        return (pip_result_t){0};
    }
    for (int i=1;i+1<n;i++) {
        int j=i+1;
        if (j+1<n && phrase(w+i,2,"i mean")) j++;
        else if (!IN(w[i],"sorry","actually","no")) continue;
        pip_result_t a=clause(w,i,true), b=clause(w+j,n-j,true);
        pip_command_t c=a.commands[0];
        if (!a.outcome) {
            c=command(PIP_TIMER_START);
            a.outcome=slot(&c,DUR,w,i)?PIP_COMMAND:PIP_CLARIFY;
        }
        if (a.outcome==PIP_COMMAND) {
            for (int f=0;f<=FROM;f++) if ((f==DUR || f==FROM || f==TIME) &&
                (fields(c.intent)&(1u<<f)) && slot(&c,f,w+j,n-j)) return single(c);
            return b;
        }
        if (b.outcome==PIP_COMMAND) return b;
        break;
    }
    return parts(w,n,true);
}
static bool other(pip_result_t r) {
    return r.outcome==PIP_COMMAND && (r.count!=1 || r.commands[0].intent!=PIP_TIMER_SUBTRACT);
}
static bool shorter_by(Word *w, int n) {
    if (!contains(w,n,"shorter") || contains(w,n,"longer")) return false;
    for (int j=1;j<n;j++) if (unit(w[j]))
        for (int i=0;i<j;i++) if (duration(w+i,j+1-i)>=0) return true;
    return false;
}
static bool agree(const pip_result_t *a, const pip_result_t *b) {
    if (a->count!=b->count) return false;
    for (int i=0;i<a->count;i++) {
        const pip_command_t *x=a->commands+i, *y=b->commands+i;
        if (x->intent!=y->intent || x->target!=y->target || strcmp(x->name,y->name) ||
            x->hour!=y->hour || x->minute!=y->minute || x->day!=y->day ||
            x->meridiem!=y->meridiem || x->duration_s!=y->duration_s || x->from_s!=y->from_s ||
            x->work_s!=y->work_s || x->short_break_s!=y->short_break_s ||
            x->long_break_s!=y->long_break_s || x->rounds!=y->rounds) return false;
    }
    return true;
}

void pip_text_understand(const char *fixed, pip_result_t *out) {
    if (!out) return;
    *out=(pip_result_t){.intent=PIP_NO_INTENT};
    Word *w=scratch.words;
    int n=split(fixed?fixed:"",true);
    if (n<0) return;
    if (!n) w[n++]="um";
    bool shorter=shorter_by(w,n);
    Prediction p=predict(w,n,shorter);
    pip_result_t r={0};
    if (!p.outcome) r=decode(w,n,&p);
#ifdef PIP_TEXT_SECOND
    if (!p.outcome && !r.outcome && lean>0) r=loose(w,n,&p);
#endif
    if (shorter && other(r)) r=(pip_result_t){0};

    // Agreement override can commit a confident command without the grammar.
    // For any other prediction only the grammar can supply a clarification.
    if (r.outcome==PIP_COMMAND && p.confident && p.score>=-3.f) { *out=r; return; }
    pip_result_t g=grammar(w,n);
    if (g.outcome==PIP_CLARIFY) *out=g;
    if (r.outcome!=PIP_COMMAND || g.outcome!=PIP_COMMAND || (shorter && other(g)) ||
        !agree(&r,&g)) return;
    if (p.score>=-3.f) *out=r;
    else if (p.command>=.5f) {
        int need=required(p.intent[0]);
        if (p.count==2) *out=clarify(PIP_NO_INTENT,PIP_SPLIT);
        else *out=clarify(p.intent[0],need==TIME?PIP_TIME:need<0?PIP_VALUE:PIP_DURATION);
    }
}

const char *pip_intent_name(int intent) {
    return intent>=0 && intent<LEN(intents)?intents[intent]:NULL;
}
static Word quoted(Word s, char *b) {
    if (!s) return "null";
    snprintf(b,64,"\"%.60s\"",s);
    return b;
}
static Word numeric(int value, char *b) {
    if (value<0) return "null";
    snprintf(b,16,"%d",value);
    return b;
}
int pip_text_json(const pip_result_t *r, char *out, int cap) {
    static const Word missing[]={"duration","split","target","time","value"};
    static const Word targets[]={NULL,"implicit","all","name"};
    static const Word ap[]={NULL,"am","pm"}, day[]={NULL,"today","tomorrow"};
    if (!out || cap<=0 || !r) return -1;
    int at=0;
    char buf[64], extra[64];
#define ADD(...) do { int len=snprintf(out+at,cap-at,__VA_ARGS__); \
    if (len<0 || len>=cap-at) { return -1; } at+=len; } while (0)
    if (r->outcome==PIP_REJECT) ADD("{\"outcome\":\"reject\"}");
    else if (r->outcome==PIP_CLARIFY) {
        if ((unsigned)r->missing>=LEN(missing)) return -1;
        ADD("{\"outcome\":\"clarify\",\"intent\":%s,\"missing\":\"%s\"}",
            quoted(pip_intent_name(r->intent),buf),missing[r->missing]);
    } else {
        if (r->count<1 || r->count>2) return -1;
        ADD("{\"outcome\":\"command\",\"commands\":[");
        for (int i=0;i<r->count;i++) {
            const pip_command_t *c=r->commands+i;
            Word intent=pip_intent_name(c->intent);
            if (!intent || !memchr(c->name,0,sizeof c->name)) return -1;
            ADD("%s{\"intent\":\"%s\"",i?",":"",intent);
            unsigned mask=fields(c->intent);
            if (mask&(1u<<DUR)) ADD(",\"duration_s\":%s",numeric(c->duration_s,buf));
            if (mask&(1u<<NAME)) ADD(",\"name\":%s",quoted(*c->name?c->name:NULL,buf));
            if (mask&(1u<<FROM)) ADD(",\"from_s\":%s",numeric(c->from_s,buf));
            if (mask&(1u<<TARGET)) {
                if ((unsigned)c->target>=LEN(targets) || !c->target) return -1;
                ADD(",\"target\":{\"kind\":\"%s\"",targets[c->target]);
                if (c->target==PIP_NAME) ADD(",\"name\":\"%s\"",c->name);
                ADD("}");
            }
            if (mask&(1u<<TIME)) {
                if ((unsigned)c->day>=LEN(day) || (unsigned)c->meridiem>=LEN(ap)) return -1;
                if (c->hour<0) ADD(",\"time\":null");
                else ADD(",\"time\":{\"h\":%d,\"m\":%d,\"meridiem\":%s,\"day\":%s}",
                         c->hour,c->minute,quoted(ap[c->meridiem],buf),quoted(day[c->day],extra));
            }
            if (mask&(1u<<WORK)) {
                ADD(",\"work_s\":%s",numeric(c->work_s,buf));
                ADD(",\"short_break_s\":%s",numeric(c->short_break_s,buf));
                ADD(",\"rounds\":%s",numeric(c->rounds,buf));
                ADD(",\"long_break_s\":%s",numeric(c->long_break_s,buf));
            }
            ADD("}");
        }
        ADD("]}");
    }
#undef ADD
    return at;
}

#ifdef PIP_TEXT_TEST
size_t pip_text_scratch_bytes(void) { return sizeof scratch; }
size_t pip_text_weight_bytes(void) {
    return sizeof embedding + sizeof embedding_scale +
        sizeof fw_ih + sizeof fw_ih_scale + sizeof fw_ih_bias +
        sizeof fw_hh + sizeof fw_hh_scale + sizeof fw_hh_bias +
        sizeof bw_ih + sizeof bw_ih_scale + sizeof bw_ih_bias +
        sizeof bw_hh + sizeof bw_hh_scale + sizeof bw_hh_bias +
        sizeof heads_weight + sizeof heads_weight_scale + sizeof heads_bias +
        sizeof bio + sizeof bio_scale + sizeof bio_bias;
}
#endif
