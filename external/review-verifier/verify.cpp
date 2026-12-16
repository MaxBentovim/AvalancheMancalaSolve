// Standalone C++17 check of selected Avalanche results, with six pits per side.
// Compile with g++ -std=c++17 -O3 verify.cpp -o verify
// Run ./verify 4 or ./verify 6. No transposition table or precomputed values.
// Board in physical sowing order, including both stores. A plays first.
#include <array>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
using Board = std::array<int,14>;
using namespace std;
uint64_t visited=0;

int row(const Board &b, int who) {
    return accumulate(b.begin()+7*who,b.begin()+7*who+6,0);
}
int store(int who) { return 7*who+6; }

// Plays a single pick including all relays. Return the next player.
int pick(Board &b, int who, int pit) {
    int i=7*who+pit-1;
    if (pit<1 || pit>6 || b[i]<=0) throw logic_error("illegal pick");
    while (true) {
        int hand=b[i];
        b[i]=0;
        while (hand--) {
            i=(i+1)%14;
            if (i==store(1-who)) i=(i+1)%14;
            ++b[i];
        }
        if (i==store(who)) return who;
        if (b[i]==1) return 1-who;
    }
}

Board opening(int k, const string &moves) {
    Board b;
    b.fill(k);
    b[6]=b[13]=0;
    int next=0;
    for(char c:moves) {
        if (next!=0 || !row(b,0) || !row(b,1)) throw logic_error("turn ended early");
        next=pick(b,0,c-'0');
    }
    if (next==0 && row(b,0)>0) throw logic_error("incomplete opening");
    cout<<"opening "<<moves<<"    board";
    for(int n:b) cout<<" "<<n;
    cout<<endl;
    return b;
}

// Can the named player secure at least target seeds? Their choices are OR
// nodes and all replies by the opponent are AND nodes. Both players use the
// same fixed physical board. For m=6 the two end rules coincide by Lemma 2.
bool guarantee(const Board &b, int who, int named, int target) {
    ++visited;
    if (b[store(named)]>=target) return true;
    const int a=row(b,named), d=row(b,1-named);
    if (a==0 || d==0) return b[store(named)]+a>=target;
    if (b[store(named)]+a+d<target) return false;
    const bool choose=(who==named);
    // Explore continuations before passes, and prefer more banked seeds.
    struct Move { Board s; int next, priority; };
    Move moves[6];
    int count=0;
    for(int i=6;i>=1;--i) if(b[7*who+i-1]) {
        Board next=b;
        int player=pick(next,who,i);
        int score=next[store(who)]+100*(player==who);
        int j=count++;
        while(j && moves[j-1].priority<score) {moves[j]=moves[j-1];--j;}
        moves[j]={next,player,score};
    }
    for(int i=0;i<count;i++)
        if (guarantee(moves[i].s,moves[i].next,named,target)==choose) return choose;
    return !choose;
}

void prove(const Board &b,int who,int named,int target) {
    visited=0;
    if(!guarantee(b,who,named,target)) throw logic_error("claim failed");
    cout<<char('A'+named)<<" guarantees at least "<<target<<" ("<<visited<<" nodes)"<<endl;
}

int main(int argc,char **argv) {
    if (argc!=2 || (string(argv[1])!="4" && string(argv[1])!="6")) {
        cerr<<"Usage: ./verify 4 or ./verify 6"<<endl; return 2;
    }
    int k=stoi(argv[1]);
    Board pie=opening(k,k==6?"151323523161352":"21112462");
    prove(pie,1,0,6*k);
    prove(pie,1,1,6*k);
    cout<<"Pie draw verified."<<endl;
    Board win=opening(k,k==6?"15251564434253321561345154266263656":"63251155613462665262646561");
    prove(win,1,0,12*k-3);
    if (k==6) {
        cout<<"Ordinary 6x6 lower bound verified. See the proof for the upper bound."<<endl;
        return 0;
    }
    // From the original start B must be able to save three seeds against
    // every opening, establishing the complementary upper bound.
    Board start;
    start.fill(k); start[6]=start[13]=0;
    prove(start,0,1,3);
    cout<<"Ordinary game verified: "<<12*k-3<<" to 3."<<endl;
}
