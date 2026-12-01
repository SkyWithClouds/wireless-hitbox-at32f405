#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// Inspect Feature main items in their global usage-page / report-ID scope.
static inline unsigned auth_caps(const uint8_t *p,size_t len)
{
    struct globals {unsigned page,id;} g={0}, stack[4];
    unsigned depth=0, caps=0;
    for(size_t i=0;i<len;){
        unsigned h=p[i++], n=h&3, v=0;
        if(h==0xfe){if(len-i<2 || p[i]>len-i-2)return 0;i+=2+p[i];continue;}
        if(n==3)n=4;
        if(n>len-i)return 0;
        for(unsigned j=0;j<n;j++)v|=(unsigned)p[i++]<<(8*j);
        switch(h&0xfc){
        case 0x04:g.page=v;break;
        case 0x84:g.id=v;break;
        case 0xa4:if(depth==4)return 0;stack[depth++]=g;break;
        case 0xb4:if(!depth)return 0;g=stack[--depth];break;
        case 0xb0:
            if((g.page==0xff80 || g.page==0xfff0) && g.id>=0xf0 && g.id<=0xf3)
                caps|=1u<<(g.id-0xf0);
            break;
        }
    }
    return caps;
}
enum auth_phase { AUTH_RESET, CHALLENGE, POLL_STATUS, READ_SIGNATURE };
struct auth_state { enum auth_phase phase; unsigned page,chunk; uint8_t nonce; };
static inline unsigned auth_length(unsigned id){
    return id==0xf0 || id==0xf1 ? 64 : id==0xf2 ? 16 : id==0xf3 ? 8 : 0;
}
static inline bool auth_accept(const struct auth_state *s,unsigned id,bool get,
                               const uint8_t *b,unsigned n)
{
    if(!auth_length(id) || n!=auth_length(id))return false;
    if(id==0xf0)return !get && b[0]==id && (b[2]==0 ||
        (s->phase==CHALLENGE && s->page==b[2] && s->nonce==b[1]));
    if(!get)return false;
    return id==0xf3 || (id==0xf2 && (s->phase==POLL_STATUS || s->phase==READ_SIGNATURE)) ||
           (id==0xf1 && s->phase==READ_SIGNATURE);
}
// Advance only after transfer completion from the same physical USB session.
static inline bool auth_complete(struct auth_state *s,unsigned id,const uint8_t *b)
{
    if(b[0]!=id)return false;
    if(id==0xf3){*s=(struct auth_state){0};return true;}
    if(id==0xf0){
        s->nonce=b[1];s->page=b[2]+1;s->chunk=0;
        s->phase=s->page==5?POLL_STATUS:CHALLENGE;
    } else {
        if(b[1]!=s->nonce)return false;
        if(id==0xf2){if(b[2]==0)s->phase=READ_SIGNATURE;}
        else if(id==0xf1){if(b[2]!=s->chunk)return false;if(++s->chunk==19)s->phase=AUTH_RESET;}
        else return false;
    }
    return true;
}
