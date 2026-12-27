#include "pip_text.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

size_t pip_text_scratch_bytes(void);
size_t pip_text_weight_bytes(void);

static uint32_t random32(void) {
    static uint32_t x=71547;
    x^=x<<13;
    x^=x>>17;
    x^=x<<5;
    return x;
}

static void fuzz(void) {
    char raw[768], fixed[1024], json[1024];
    pip_result_t r;
    for (int i=0;i<20000;i++) {
        int n=(int)(random32()%sizeof raw);
        char *s=raw+sizeof raw-1-n;
        for (int j=0;j<n;j++) {
            unsigned byte=random32();
            if (i%3==0) s[j]=(char)(byte&255);
            else if (i%3==1) s[j]=(char)(1+byte%255);
            else s[j]=byte%6?(char)('a'+byte%26):' ';
        }
        s[n]=0;
        int cap=(int)(random32()%(sizeof fixed+1));
        char *dst=fixed+sizeof fixed-cap;
        int k=pip_text_repair(s,dst,cap);
        assert(!cap || memchr(dst,0,(size_t)cap));
        pip_text_understand(s,&r);
        if (k>=0) {
            assert(k<cap && dst[k]==0);
            pip_text_understand(dst,&r);
        }
        cap=(int)(random32()%(sizeof json+1));
        k=pip_text_json(&r,json+sizeof json-cap,cap);
        assert(k<0 || (k<cap && json[sizeof json-cap+k]==0));
    }
    fprintf(stderr,"20000 random inputs completed\n");
}

int main(int argc, char **argv) {
    if (argc!=2) {
        fprintf(stderr,"usage: %s cases.tsv\n",argv[0]);
        return 2;
    }
    FILE *input=fopen(argv[1],"r");
    if (!input) {
        perror(argv[1]);
        return 2;
    }
    char line[4096], fixed[1024], json[1024];
    pip_result_t r;
    int rows=0, repairs=0, results=0, shown=0;
    double ticks=0;
    while (fgets(line,sizeof line,input)) {
        char *want_fixed=strchr(line,'\t');
        if (!want_fixed) {
            fprintf(stderr,"malformed TSV at row %d\n",rows+1);
            fclose(input);
            return 2;
        }
        *want_fixed++=0;
        char *want_json=strchr(want_fixed,'\t');
        if (!want_json) {
            fprintf(stderr,"missing result at row %d\n",rows+1);
            fclose(input);
            return 2;
        }
        *want_json++=0;
        want_json[strcspn(want_json,"\r\n")]=0;
        clock_t start=clock();
        int k=pip_text_repair(line,fixed,sizeof fixed);
        pip_text_understand(fixed,&r);
        ticks+=(double)(clock()-start);
        int len=pip_text_json(&r,json,sizeof json);
        int bad_fixed=k<0 || strcmp(want_fixed,fixed);
        int bad_json=len<0 || strcmp(want_json,json);
        repairs+=!!bad_fixed;
        results+=!!bad_json;
        rows++;
        if ((bad_fixed || bad_json) && shown<10) {
            fprintf(stderr,"row %d\n",rows);
            if (bad_fixed) fprintf(stderr,"  fixed expected %s\n  fixed got      %s\n",want_fixed,fixed);
            if (bad_json) fprintf(stderr,"  result expected %s\n  result got      %s\n",want_json,
                                  len<0?"<serialization failed>":json);
            shown++;
        }
    }
    int io_error=ferror(input);
    fclose(input);
    fprintf(stderr,"fixed %d/%d, result %d/%d\n",rows-repairs,rows,rows-results,rows);
    fprintf(stderr,"weights %zu bytes, scratch %zu bytes\n",
            pip_text_weight_bytes(),pip_text_scratch_bytes());
    if (rows) fprintf(stderr,"%.3f ms/sentence CPU, repair + inference\n",
                      1000*ticks/CLOCKS_PER_SEC/rows);
    fuzz();
    return io_error || rows!=12000 || repairs!=0 || results>6;
}
