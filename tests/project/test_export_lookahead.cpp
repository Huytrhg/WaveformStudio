#include "timelineexportlookahead.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>
using WfsExportLookahead::Slots;
using Buffer=std::vector<unsigned char>;
static unsigned long long checks=0;
static void check(bool ok){++checks;if(!ok){std::cerr<<"FAIL "<<checks<<'\n';std::exit(1);}}
static Buffer frame(int i){return Buffer(67,static_cast<unsigned char>(i%251));}
int main(){
    std::mt19937 rng(20261212);
    // Exercise every short scheduled/decoded length, including zero native
    // frames (existing recovery), early EOF, one-frame and full segments.
    for(int n=1;n<=40;++n)for(int decoded=0;decoded<=n;++decoded)for(int mask=0;mask<8;++mask){
        Slots<Buffer> slots;int next=0,reads=0,successors=0,taken=0,retired=0;
        auto read=[&](Buffer &b){++reads;if(next>=decoded){b.assign(17,0xfa);return false;}b=frame(++next);return true;};
        bool hold=false;
        for(int i=0;i<n;++i){
            if(!hold){
                const bool pending=slots.pending();
                if(slots.advance(read)){if(pending)++taken;}
                else{
                    hold=true;
                    if(!slots.hasGood())check(slots.recover([](Buffer &b){b=frame(0);return true;}));
                }
            }
            const int expected=std::min(i+1,decoded);
            const bool request=!hold && (mask==0 || (mask==1?i%2==0:rng()%2==0));
            Buffer *disposable=request?slots.retireCurrent(i+1<n,read):nullptr;
            if(disposable){
                ++retired;++successors;check(!hold&&i+1<n&&slots.pending());
                check(*disposable==frame(expected));check(slots.lastGood()==frame(expected+1));
                std::fill(disposable->begin(),disposable->end(),0xde);
                check(slots.lastGood()==frame(expected+1));
                check(slots.retireCurrent(true,read)==nullptr);
            }else check(slots.lastGood()==frame(expected));
            if(hold){check(!slots.pending());check(slots.retireCurrent(true,read)==nullptr);}
        }
        check(next==decoded);check(!slots.pending());check(retired==successors&&successors==taken);
        check(reads==decoded+(decoded<n?1:0));
        check(slots.lastGood()==frame(decoded));
    }
    // Errors/cancel after writing partial bytes must not publish the scratch.
    for(int kind=0;kind<3;++kind){
        Slots<Buffer> slots;
        auto good=[](Buffer &b){b=frame(7);return true;};
        check(slots.advance(good));
        bool threw=false;
        try{slots.retireCurrent(true,[&](Buffer &b)->bool{
            b.assign(17,0xff);if(kind==0)throw std::runtime_error("partial");
            if(kind==1)throw 42;
            return false;
        });}catch(...){threw=true;}
        check(threw==(kind!=2));check(!slots.pending());check(slots.lastGood()==frame(7));
        if(kind==2){int calls=0;check(!slots.advance([&](Buffer &){++calls;return true;}));check(calls==0);}
    }
    {Slots<Buffer> slots;int reads=0;auto reader=[&](Buffer &b){++reads;b=frame(1);return true;};
     check(slots.retireCurrent(true,reader)==nullptr);check(reads==0);check(slots.advance(reader));
     check(slots.retireCurrent(false,reader)==nullptr);check(reads==1);check(!slots.pending());}
    std::cout<<"PASS "<<checks<<" successor/held-frame ownership checks\n";
}
