#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_VARS     512
#define MAX_LIST     128
#define MAX_LINES    4096
#define MAX_LINE_LEN 1024
#define MAX_STACK    256
#define MAX_LABELS   256
#define MAX_WIDGETS  256
#define T_NUM  0
#define T_STR  1
#define T_LIST 2

typedef struct {
    char name[64];
    int  type;
    long long num;
    char str[512];
    long long list_num[MAX_LIST];
    char list_str[MAX_LIST][256];
    int  list_size;
    int  list_is_str;
} Var;

typedef struct { char lines[MAX_LINES][MAX_LINE_LEN]; int count; } Program;
typedef struct { char name[64]; int line; } Label;
typedef struct { int type; char id[64]; HWND hwnd; char on_click[64]; } Widget;

static Var     vars[MAX_VARS];
static int     var_count = 0;
static Program prog;
static Label   labels[MAX_LABELS];
static int     label_count = 0;
static Widget  widgets[MAX_WIDGETS];
static int     widget_count = 0;
static HWND    main_window = NULL;
static HINSTANCE g_hInst;
static int     ip = 0;
static int     running = 1;
static long long num_stk[MAX_STACK];
static int       stk_top = 0;

static HANDLE hOut;

static void out_str(const char* s) {
    DWORD written;
    WriteConsoleA(hOut, s, (DWORD)strlen(s), &written, NULL);
}

static void out_num(long long n) {
    char buf[32];
    sprintf(buf, "%lld", n);
    out_str(buf);
}

static char* trim(char* s) {
    while (*s == ' ' || *s == '\t') s++;
    int len = (int)strlen(s);
    while (len > 0 && (s[len-1]=='\r'||s[len-1]=='\n'||s[len-1]==' '||s[len-1]=='\t'))
        s[--len] = 0;
    return s;
}

static int is_num_str(const char* s) {
    if (!s || !*s) return 0;
    const char* p = s;
    if (*p == '-') p++;
    if (!*p) return 0;
    while (*p) { if (!isdigit((unsigned char)*p++)) return 0; }
    return 1;
}

static Var* find_var(const char* name) {
    for (int i = 0; i < var_count; i++)
        if (strcmp(vars[i].name, name) == 0) return &vars[i];
    return NULL;
}

static Var* get_or_create(const char* name) {
    Var* v = find_var(name);
    if (!v) {
        if (var_count >= MAX_VARS) return NULL;
        v = &vars[var_count++];
        strncpy(v->name, name, 63); v->name[63] = 0;
        v->type = T_NUM; v->num = 0; v->str[0] = 0; v->list_size = 0;
    }
    return v;
}

static void unquote(const char* tok, char* out) {
    if (tok[0] == '"') {
        int len = (int)strlen(tok);
        int j = 0;
        for (int i = 1; i < len && tok[i] != '"'; i++) out[j++] = tok[i];
        out[j] = 0;
    } else {
        strcpy(out, tok);
    }
}

static void resolve_str(const char* tok, char* out);
static long long resolve_num(const char* tok);

static void resolve_str(const char* tok, char* out) {
    if (tok[0] == '"') { unquote(tok, out); return; }
    if (is_num_str(tok)) { sprintf(out, "%lld", atoll(tok)); return; }
    Var* v = find_var(tok);
    if (v) {
        if (v->type == T_STR) strcpy(out, v->str);
        else sprintf(out, "%lld", v->num);
        return;
    }
    strcpy(out, tok);
}

static long long resolve_num(const char* tok) {
    if (tok[0] == '"') return 0;
    if (is_num_str(tok)) return atoll(tok);
    Var* v = find_var(tok);
    if (v) return (v->type == T_STR) ? atoll(v->str) : v->num;
    return 0;
}

static void split_tokens(char* line, char tok[16][MAX_LINE_LEN], int* tc) {
    *tc = 0;
    char* p = line;
    while (*p && *tc < 16) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        int j = 0;
        if (*p == '"') {
            tok[*tc][j++] = *p++;
            while (*p && *p != '"') tok[*tc][j++] = *p++;
            if (*p == '"') tok[*tc][j++] = *p++;
        } else {
            while (*p && *p != ' ' && *p != '\t') tok[*tc][j++] = *p++;
        }
        tok[*tc][j] = 0;
        (*tc)++;
    }
}

static void exec_line(int ln);
static void exec_func(const char* name);
static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);

static void exec_func(const char* name) {
    for (int i = 0; i < label_count; i++) {
        if (strcmp(labels[i].name, name) == 0) {
            int saved = ip;
            ip = labels[i].line + 1;
            while (ip < prog.count) {
                char tmp[MAX_LINE_LEN]; strcpy(tmp, prog.lines[ip]);
                char* t = trim(tmp);
                if (strcmp(t,"end")==0 || strcmp(t,"return")==0) { ip++; break; }
                int cur = ip++; exec_line(cur);
            }
            ip = saved;
            return;
        }
    }
}

static Widget* find_widget(const char* id) {
    for (int i = 0; i < widget_count; i++)
        if (strcmp(widgets[i].id, id) == 0) return &widgets[i];
    return NULL;
}

static void exec_line(int ln) {
    char buf[MAX_LINE_LEN];
    strcpy(buf, prog.lines[ln]);
    char* line = trim(buf);
    if (!line[0] || line[0] == ';' || line[0] == '#') return;

    char tok[16][MAX_LINE_LEN]; int tc = 0;
    split_tokens(line, tok, &tc);
    if (!tc) return;
    char* cmd = tok[0];

    if ((strcmp(cmd,"var")==0 || strcmp(cmd,"set")==0) && tc >= 3) {
        Var* v = get_or_create(tok[1]); if (!v) return;
        if (tok[2][0] == '[') {
            v->type = T_LIST; v->list_size = 0; v->list_is_str = 0;
            for (int i = 3; i < tc; i++) {
                char t2[MAX_LINE_LEN]; strcpy(t2, tok[i]);
                int tlen = (int)strlen(t2);
                if (tlen > 0 && t2[tlen-1] == ']') t2[tlen-1] = 0;
                if (t2[0] == 0) continue;
                if (v->list_size >= MAX_LIST) break;
                if (t2[0] == '"') {
                    v->list_is_str = 1;
                    unquote(t2, v->list_str[v->list_size]);
                } else {
                    v->list_num[v->list_size] = resolve_num(t2);
                }
                v->list_size++;
            }
        } else if (tok[2][0] == '"') {
            v->type = T_STR;
            char full[512] = "";
            for (int i = 2; i < tc; i++) {
                char tmp2[512]; resolve_str(tok[i], tmp2);
                if (i > 2) strcat(full, " ");
                strcat(full, tmp2);
            }
            strcpy(v->str, full);
        } else {
            v->type = T_NUM; v->num = resolve_num(tok[2]);
        }
        return;
    }

    if (strcmp(cmd,"print")==0) {
        for (int i = 1; i < tc; i++) {
            char tmp[512]; resolve_str(tok[i], tmp);
            out_str(tmp);
            if (i < tc-1) out_str(" ");
        }
        out_str("\r\n");
        return;
    }

    if (strcmp(cmd,"nl")==0) { out_str("\r\n"); return; }

    if (strcmp(cmd,"input")==0 && tc >= 2) {
        if (tc >= 3) { char tmp[512]; resolve_str(tok[2], tmp); out_str(tmp); }
        char ibuf[512]; DWORD rd;
        ReadConsoleA(GetStdHandle(STD_INPUT_HANDLE), ibuf, sizeof(ibuf)-1, &rd, NULL);
        ibuf[rd] = 0;
        for (int i = (int)rd-1; i >= 0 && (ibuf[i]=='\r'||ibuf[i]=='\n'); i--) ibuf[i]=0;
        Var* v = get_or_create(tok[1]); if (!v) return;
        if (is_num_str(ibuf)) { v->type = T_NUM; v->num = atoll(ibuf); }
        else { v->type = T_STR; strcpy(v->str, ibuf); }
        return;
    }

    if (strcmp(cmd,"add")==0 && tc>=3) {
        Var* v = get_or_create(tok[1]); if (!v) return;
        if (v->type == T_STR) { char tmp[512]; resolve_str(tok[2],tmp); strcat(v->str,tmp); }
        else v->num += resolve_num(tok[2]);
        return;
    }
    if (strcmp(cmd,"sub")==0 && tc>=3) { Var* v=find_var(tok[1]); if(v) v->num -= resolve_num(tok[2]); return; }
    if (strcmp(cmd,"mul")==0 && tc>=3) { Var* v=find_var(tok[1]); if(v) v->num *= resolve_num(tok[2]); return; }
    if (strcmp(cmd,"div")==0 && tc>=3) {
        Var* v=find_var(tok[1]); if(!v) return;
        long long d=resolve_num(tok[2]);
        if (d==0) { out_str("Error: div by zero\r\n"); return; }
        v->num /= d; return;
    }
    if (strcmp(cmd,"mod")==0 && tc>=3) {
        Var* v=find_var(tok[1]); if(!v) return;
        long long d=resolve_num(tok[2]);
        if (d!=0) v->num %= d;
        return;
    }
    if (strcmp(cmd,"inc")==0 && tc>=2) { Var* v=find_var(tok[1]); if(v) v->num++; return; }
    if (strcmp(cmd,"dec")==0 && tc>=2) { Var* v=find_var(tok[1]); if(v) v->num--; return; }

    /* ---- if ---- */
    if (strcmp(cmd,"if")==0 && tc>=4) {
        char ls[512], rs[512];
        resolve_str(tok[1],ls); resolve_str(tok[3],rs);
        long long ln2=resolve_num(tok[1]), rn=resolve_num(tok[3]);
        char* op=tok[2];
        int cond=0;
        int both_num = is_num_str(tok[1]) || find_var(tok[1]) != NULL;
        Var* lv = find_var(tok[1]);
        int left_is_str = (tok[1][0]=='"') || (lv && lv->type==T_STR);
        Var* rv2 = find_var(tok[3]);
        int right_is_str = (tok[3][0]=='"') || (rv2 && rv2->type==T_STR);
        if (left_is_str || right_is_str) {
            if (strcmp(op,"==")==0) cond = strcmp(ls,rs)==0;
            else if (strcmp(op,"!=")==0) cond = strcmp(ls,rs)!=0;
        } else {
            if      (strcmp(op,"==")==0) cond = ln2==rn;
            else if (strcmp(op,"!=")==0) cond = ln2!=rn;
            else if (strcmp(op,">")==0)  cond = ln2>rn;
            else if (strcmp(op,"<")==0)  cond = ln2<rn;
            else if (strcmp(op,">=")==0) cond = ln2>=rn;
            else if (strcmp(op,"<=")==0) cond = ln2<=rn;
        }
        (void)both_num;
        if (!cond) {
            int depth=1;
            while (ip < prog.count) {
                char tmp2[MAX_LINE_LEN]; strcpy(tmp2,prog.lines[ip]);
                char* t2=trim(tmp2);
                char tk2[16][MAX_LINE_LEN]; int tc2=0;
                split_tokens(t2,tk2,&tc2);
                if (tc2>0) {
                    if (strcmp(tk2[0],"if")==0) depth++;
                    else if (strcmp(tk2[0],"endif")==0) { depth--; if(depth==0){ip++;break;} }
                    else if (depth==1 && strcmp(tk2[0],"else")==0) { ip++; break; }
                    else if (depth==1 && strcmp(tk2[0],"elif")==0) {
                        /* treat elif as new if */
                        int cur=ip++; exec_line(cur); return;
                    }
                }
                ip++;
            }
        }
        return;
    }

    if (strcmp(cmd,"elif")==0 || strcmp(cmd,"else")==0) {
        int depth=1;
        while (ip < prog.count) {
            char tmp2[MAX_LINE_LEN]; strcpy(tmp2,prog.lines[ip]);
            char* t2=trim(tmp2);
            char tk2[16][MAX_LINE_LEN]; int tc2=0;
            split_tokens(t2,tk2,&tc2);
            if (tc2>0) {
                if (strcmp(tk2[0],"if")==0) depth++;
                else if (strcmp(tk2[0],"endif")==0) { depth--; if(depth==0){ip++;break;} }
            }
            ip++;
        }
        return;
    }
    if (strcmp(cmd,"endif")==0) return;

    if (strcmp(cmd,"while")==0 && tc>=4) {
        int loop_start=ln;
        while (1) {
            long long lv2=resolve_num(tok[1]), rv3=resolve_num(tok[3]);
            char* op=tok[2]; int cond=0;
            if      (strcmp(op,"==")==0) cond=lv2==rv3;
            else if (strcmp(op,"!=")==0) cond=lv2!=rv3;
            else if (strcmp(op,">")==0)  cond=lv2>rv3;
            else if (strcmp(op,"<")==0)  cond=lv2<rv3;
            else if (strcmp(op,">=")==0) cond=lv2>=rv3;
            else if (strcmp(op,"<=")==0) cond=lv2<=rv3;
            if (!cond) {
                while (ip<prog.count) {
                    char tmp2[MAX_LINE_LEN]; strcpy(tmp2,prog.lines[ip]);
                    if (strcmp(trim(tmp2),"endwhile")==0){ip++;break;}
                    ip++;
                }
                break;
            }
            int saved=ip; ip=loop_start+1;
            while (ip<prog.count) {
                char tmp2[MAX_LINE_LEN]; strcpy(tmp2,prog.lines[ip]);
                if (strcmp(trim(tmp2),"endwhile")==0){ip++;break;}
                int cur=ip++; exec_line(cur);
            }
            ip=saved;
        }
        return;
    }
    if (strcmp(cmd,"endwhile")==0) return;

    if (strcmp(cmd,"for")==0 && tc>=5) {
        char* vname=tok[1];
        long long from2=resolve_num(tok[2]), to2=resolve_num(tok[4]);
        long long step=(tc>=7&&strcmp(tok[5],"step")==0)?resolve_num(tok[6]):1;
        if (from2>to2&&step>0) step=-step;
        Var* v=get_or_create(vname); v->type=T_NUM; v->num=from2;
        int loop_start=ln;
        while ((step>0&&v->num<=to2)||(step<0&&v->num>=to2)) {
            int saved=ip; ip=loop_start+1;
            while (ip<prog.count) {
                char tmp2[MAX_LINE_LEN]; strcpy(tmp2,prog.lines[ip]);
                if (strcmp(trim(tmp2),"endfor")==0){ip++;break;}
                int cur=ip++; exec_line(cur);
            }
            ip=saved; v->num+=step;
        }
        while (ip<prog.count) {
            char tmp2[MAX_LINE_LEN]; strcpy(tmp2,prog.lines[ip]);
            if (strcmp(trim(tmp2),"endfor")==0){ip++;break;} ip++;
        }
        return;
    }

    if (strcmp(cmd,"foreach")==0 && tc>=4) {
        Var* lv3=find_var(tok[3]); if(!lv3||lv3->type!=T_LIST) return;
        Var* ev=get_or_create(tok[1]);
        int loop_start=ln;
        for (int idx=0; idx<lv3->list_size; idx++) {
            if (lv3->list_is_str){ev->type=T_STR;strcpy(ev->str,lv3->list_str[idx]);}
            else {ev->type=T_NUM;ev->num=lv3->list_num[idx];}
            int saved=ip; ip=loop_start+1;
            while (ip<prog.count) {
                char tmp2[MAX_LINE_LEN]; strcpy(tmp2,prog.lines[ip]);
                if (strcmp(trim(tmp2),"endfor")==0){ip++;break;}
                int cur=ip++; exec_line(cur);
            }
            ip=saved;
        }
        while (ip<prog.count) {
            char tmp2[MAX_LINE_LEN]; strcpy(tmp2,prog.lines[ip]);
            if (strcmp(trim(tmp2),"endfor")==0){ip++;break;} ip++;
        }
        return;
    }
    if (strcmp(cmd,"endfor")==0) return;

    if (strcmp(cmd,"list.add")==0&&tc>=3) {
        Var* lv4=find_var(tok[1]); if(!lv4||lv4->type!=T_LIST||lv4->list_size>=MAX_LIST) return;
        if (tok[2][0]=='"') { lv4->list_is_str=1; unquote(tok[2],lv4->list_str[lv4->list_size]); }
        else lv4->list_num[lv4->list_size]=resolve_num(tok[2]);
        lv4->list_size++; return;
    }
    if (strcmp(cmd,"list.get")==0&&tc>=4) {
        Var* lv5=find_var(tok[2]); if(!lv5||lv5->type!=T_LIST) return;
        long long idx2=resolve_num(tok[3]);
        if (idx2<0||idx2>=lv5->list_size) return;
        Var* dv=get_or_create(tok[1]); if(!dv) return;
        if (lv5->list_is_str){dv->type=T_STR;strcpy(dv->str,lv5->list_str[idx2]);}
        else{dv->type=T_NUM;dv->num=lv5->list_num[idx2];}
        return;
    }
    if (strcmp(cmd,"list.set")==0&&tc>=4) {
        Var* lv6=find_var(tok[1]); if(!lv6||lv6->type!=T_LIST) return;
        long long idx3=resolve_num(tok[2]);
        if (idx3<0||idx3>=lv6->list_size) return;
        if (tok[3][0]=='"'){lv6->list_is_str=1;unquote(tok[3],lv6->list_str[idx3]);}
        else lv6->list_num[idx3]=resolve_num(tok[3]);
        return;
    }
    if (strcmp(cmd,"list.len")==0&&tc>=3) {
        Var* lv7=find_var(tok[2]); Var* dv2=get_or_create(tok[1]);
        if(lv7&&lv7->type==T_LIST&&dv2){dv2->type=T_NUM;dv2->num=lv7->list_size;} return;
    }
    if (strcmp(cmd,"list.print")==0&&tc>=2) {
        Var* lv8=find_var(tok[1]); if(!lv8||lv8->type!=T_LIST) return;
        out_str("[");
        for (int i=0;i<lv8->list_size;i++) {
            if(lv8->list_is_str){out_str("\"");out_str(lv8->list_str[i]);out_str("\"");}
            else out_num(lv8->list_num[i]);
            if(i<lv8->list_size-1) out_str(", ");
        }
        out_str("]\r\n"); return;
    }

    if (strcmp(cmd,"str.len")==0&&tc>=3) {
        char tmp2[512]; resolve_str(tok[2],tmp2);
        Var* dv3=get_or_create(tok[1]); if(dv3){dv3->type=T_NUM;dv3->num=(long long)strlen(tmp2);} return;
    }
    if (strcmp(cmd,"str.upper")==0&&tc>=2) {
        Var* v=find_var(tok[1]);
        if(v&&v->type==T_STR) for(int i=0;v->str[i];i++) v->str[i]=(char)toupper((unsigned char)v->str[i]);
        return;
    }
    if (strcmp(cmd,"str.lower")==0&&tc>=2) {
        Var* v=find_var(tok[1]);
        if(v&&v->type==T_STR) for(int i=0;v->str[i];i++) v->str[i]=(char)tolower((unsigned char)v->str[i]);
        return;
    }
    if (strcmp(cmd,"str.concat")==0&&tc>=4) {
        Var* v=get_or_create(tok[1]); if(!v) return;
        char a[512],b[512]; resolve_str(tok[2],a); resolve_str(tok[3],b);
        v->type=T_STR; strcpy(v->str,a); strcat(v->str,b); return;
    }
    if (strcmp(cmd,"num.tostr")==0&&tc>=3) {
        Var* v=get_or_create(tok[1]); if(!v) return;
        v->type=T_STR; sprintf(v->str,"%lld",resolve_num(tok[2])); return;
    }
    if (strcmp(cmd,"str.tonum")==0&&tc>=3) {
        Var* v=get_or_create(tok[1]); if(!v) return;
        char tmp2[512]; resolve_str(tok[2],tmp2);
        v->type=T_NUM; v->num=atoll(tmp2); return;
    }

    if (strcmp(cmd,"push")==0&&tc>=2) {
        if (stk_top<MAX_STACK) num_stk[stk_top++]=resolve_num(tok[1]);
        return;
    }
    if (strcmp(cmd,"pop")==0&&tc>=2) {
        if (stk_top>0){
            Var* v=get_or_create(tok[1]); if(v){v->type=T_NUM;v->num=num_stk[--stk_top];}
        }
        return;
    }

    if (strcmp(cmd,"func")==0) return;
    if (strcmp(cmd,"end")==0||strcmp(cmd,"return")==0) return;
    if (strcmp(cmd,"call")==0&&tc>=2) { exec_func(tok[1]); return; }

    if (strcmp(cmd,"goto")==0&&tc>=2) {
        for(int i=0;i<label_count;i++)
            if(strcmp(labels[i].name,tok[1])==0){ip=labels[i].line+1;return;}
        return;
    }
    if (strcmp(cmd,"exit")==0) { running=0; PostQuitMessage(tc>=2?(int)resolve_num(tok[1]):0); return; }

    if (strcmp(cmd,"msgbox")==0&&tc>=2) {
        char msg2[512]="", ttl[256]="AsmLang";
        resolve_str(tok[1],msg2);
        if(tc>=3) resolve_str(tok[2],ttl);
        MessageBoxA(main_window,msg2,ttl,MB_OK); return;
    }
    if (strcmp(cmd,"msgbox.yesno")==0&&tc>=3) {
        char msg2[512]="", ttl[256]="AsmLang";
        resolve_str(tok[1],msg2);
        if(tc>=4) resolve_str(tok[3],ttl);
        int r=MessageBoxA(main_window,msg2,ttl,MB_YESNO);
        Var* v=get_or_create(tok[2]); if(v){v->type=T_NUM;v->num=(r==IDYES)?1:0;}
        return;
    }

    if (strcmp(cmd,"window")==0) {
        char ttl[256]="AsmLang App"; int w=400,h=300;
        if(tc>=2) resolve_str(tok[1],ttl);
        if(tc>=3) w=(int)resolve_num(tok[2]);
        if(tc>=4) h=(int)resolve_num(tok[3]);
        WNDCLASSEXA wc={0};
        wc.cbSize=sizeof(wc); wc.lpfnWndProc=WndProc; wc.hInstance=g_hInst;
        wc.hCursor=LoadCursor(NULL,IDC_ARROW);
        wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
        wc.lpszClassName="ALWnd";
        wc.hIcon=LoadIcon(NULL,IDI_APPLICATION); wc.hIconSm=wc.hIcon;
        RegisterClassExA(&wc);
        main_window=CreateWindowExA(0,"ALWnd",ttl,WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT,CW_USEDEFAULT,w,h,NULL,NULL,g_hInst,NULL);
        ShowWindow(main_window,SW_SHOW); UpdateWindow(main_window);
        Widget* wgt=&widgets[widget_count++];
        wgt->type=3; strcpy(wgt->id,"window"); wgt->hwnd=main_window;
        return;
    }
    if (strcmp(cmd,"button")==0&&tc>=6) {
        char id2[64],txt[256]; strcpy(id2,tok[1]); resolve_str(tok[2],txt);
        int x=(int)resolve_num(tok[3]),y=(int)resolve_num(tok[4]),
            w=(int)resolve_num(tok[5]),h=tc>=7?(int)resolve_num(tok[6]):30;
        char oc[64]="";
        if(tc>=9&&strcmp(tok[7],"onclick")==0) strcpy(oc,tok[8]);
        HWND hb=CreateWindowExA(0,"BUTTON",txt,WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,
            x,y,w,h,main_window,(HMENU)(UINT_PTR)(100+widget_count),g_hInst,NULL);
        Widget* wgt=&widgets[widget_count++];
        wgt->type=0; strcpy(wgt->id,id2); wgt->hwnd=hb; strcpy(wgt->on_click,oc);
        return;
    }
    if (strcmp(cmd,"label")==0&&tc>=6) {
        char id2[64],txt[256]; strcpy(id2,tok[1]); resolve_str(tok[2],txt);
        int x=(int)resolve_num(tok[3]),y=(int)resolve_num(tok[4]),
            w=(int)resolve_num(tok[5]),h=tc>=7?(int)resolve_num(tok[6]):25;
        HWND hl=CreateWindowExA(0,"STATIC",txt,WS_CHILD|WS_VISIBLE|SS_LEFT,
            x,y,w,h,main_window,(HMENU)(UINT_PTR)(100+widget_count),g_hInst,NULL);
        Widget* wgt=&widgets[widget_count++];
        wgt->type=1; strcpy(wgt->id,id2); wgt->hwnd=hl; wgt->on_click[0]=0;
        return;
    }
    if (strcmp(cmd,"edit")==0&&tc>=5) {
        char id2[64]; strcpy(id2,tok[1]);
        int x=(int)resolve_num(tok[2]),y=(int)resolve_num(tok[3]),
            w=(int)resolve_num(tok[4]),h=tc>=6?(int)resolve_num(tok[5]):25;
        char def2[256]="";
        if(tc>=8&&strcmp(tok[6],"default")==0) resolve_str(tok[7],def2);
        HWND he=CreateWindowExA(WS_EX_CLIENTEDGE,"EDIT",def2,
            WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL,
            x,y,w,h,main_window,(HMENU)(UINT_PTR)(100+widget_count),g_hInst,NULL);
        Widget* wgt=&widgets[widget_count++];
        wgt->type=2; strcpy(wgt->id,id2); wgt->hwnd=he; wgt->on_click[0]=0;
        return;
    }
    if (strcmp(cmd,"widget.text")==0&&tc>=3) {
        Widget* wgt=find_widget(tok[1]); if(!wgt) return;
        char txt[512]; resolve_str(tok[2],txt);
        SetWindowTextA(wgt->hwnd,txt); return;
    }
    if (strcmp(cmd,"widget.gettext")==0&&tc>=3) {
        Widget* wgt=find_widget(tok[2]); if(!wgt) return;
        Var* v=get_or_create(tok[1]); if(!v) return;
        char buf2[512]; GetWindowTextA(wgt->hwnd,buf2,sizeof(buf2));
        v->type=T_STR; strcpy(v->str,buf2); return;
    }
    if (strcmp(cmd,"widget.hide")==0&&tc>=2) {
        Widget* wgt=find_widget(tok[1]); if(wgt) ShowWindow(wgt->hwnd,SW_HIDE); return;
    }
    if (strcmp(cmd,"widget.show")==0&&tc>=2) {
        Widget* wgt=find_widget(tok[1]); if(wgt) ShowWindow(wgt->hwnd,SW_SHOW); return;
    }
    if (strcmp(cmd,"window.run")==0) {
        MSG msg2;
        while(GetMessageA(&msg2,NULL,0,0)){
            TranslateMessage(&msg2); DispatchMessageA(&msg2);
        }
        return;
    }

    /* ---- label: (goto target) ---- */
    if (strlen(cmd)>1 && cmd[strlen(cmd)-1]==':') return;
}

static LRESULT CALLBACK WndProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_COMMAND) {
        int idx=LOWORD(wp)-100;
        if(idx>=0&&idx<widget_count&&widgets[idx].on_click[0])
            exec_func(widgets[idx].on_click);
        return 0;
    }
    if (msg==WM_DESTROY){PostQuitMessage(0);return 0;}
    return DefWindowProcA(hwnd,msg,wp,lp);
}

static void prepass(void) {
    for (int i=0;i<prog.count;i++) {
        char buf2[MAX_LINE_LEN]; strcpy(buf2,prog.lines[i]);
        char* t=trim(buf2); int len=(int)strlen(t);
        if (len>1&&t[len-1]==':') {
            if(label_count<MAX_LABELS){
                memcpy(labels[label_count].name,t,len-1);
                labels[label_count].name[len-1]=0;
                labels[label_count].line=i;
                label_count++;
            }
        }
        if (strncmp(t,"func ",5)==0) {
            if(label_count<MAX_LABELS){
                strcpy(labels[label_count].name,t+5);
                labels[label_count].line=i;
                label_count++;
            }
        }
    }
}

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    g_hInst = GetModuleHandleA(NULL);

    if (argc < 2) { out_str("Usage: asmlang <file.al>\r\n"); return 1; }

    FILE* f = fopen(argv[1], "r");
    if (!f) { out_str("Error: cannot open file\r\n"); return 1; }

    prog.count = 0;
    while (prog.count < MAX_LINES && fgets(prog.lines[prog.count], MAX_LINE_LEN, f))
        prog.count++;
    fclose(f);

    prepass();

    ip = 0;
    while (ip < prog.count && running) {
        char tmp2[MAX_LINE_LEN]; strcpy(tmp2, prog.lines[ip]);
        char* t = trim(tmp2);
        char tk2[16][MAX_LINE_LEN]; int tc2=0;
        split_tokens(t, tk2, &tc2);
        if (tc2>0 && strcmp(tk2[0],"func")==0) {
            ip++;
            while (ip<prog.count) {
                char tmp3[MAX_LINE_LEN]; strcpy(tmp3,prog.lines[ip]);
                char* t3=trim(tmp3);
                if(strcmp(t3,"end")==0||strcmp(t3,"return")==0){ip++;break;}
                ip++;
            }
            continue;
        }
        int cur=ip++; exec_line(cur);
    }
    return 0;
}