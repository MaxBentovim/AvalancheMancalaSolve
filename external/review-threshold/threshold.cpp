// Standalone verification of selected Avalanche 1.2 claims. C++17.
// Build: g++ -O3 -std=c++17 threshold.cpp -o threshold
// Run: see README.md.
// The release supplies candidate lines, margins and counts. No solver code is used.
// Physical board, both stores. Boolean search over a fixed final score.
// The immediate end test is equivalent for m >= 2 (paper, Corollary 1).
#include <array>
#include <cstdint>
#include <iostream>
#include <algorithm>
#include <string>
#include <stdexcept>
#include <unordered_set>
#include <vector>
using namespace std;
using Board=array<uint8_t,14>;
struct H {
    size_t operator()(Board const &b)const {
        uint64_t h=41;
        for(int v:b)h=131*h+v;
        h^=h>>30; h*=0xbf58476d1ce4e5b9ULL; h^=h>>27;
        return h;
    }
};
struct Entry {Board board; uint8_t lo,negHi;};
struct Game {
    int m,n,half,step;
    Board start{};
    vector<Entry> cache;
    Game(int pits,int seeds,int bits):m(pits),n(seeds),half(m*n),step(m+1),cache(size_t(1)<<bits){
        for(int i=0;i<m;i++) start.at(i)=start.at(i+step)=n;
    }
    int row(Board const &b,int p)const {
        int count=0;
        for(int i=p*step;i<p*step+m;++i) count+=b[i];
        return count;
    }
    // Return player to act. Slots in order: A row, A store, B row, B store.
    int pick(Board &b,int player,int pit)const {
        int pos=step*player+pit-1;
        if (pit<1 || pit>m || b[pos]==0) throw logic_error("invalid pick");
        while(true){
            int hand=b[pos]; b[pos]=0;
            for(int i=0;i<hand;i++){
                do { if(++pos==2*step)pos=0; }while(pos==step*(1-player)+m);
                b[pos]++;
            }
            if(pos==step*player+m)return player;
            if(b[pos]==1)return 1-player;
        }
    }
    // Can seat A force at least goal? A has an existential choice.
    // B has a universal choice. Both cutoffs are consequences of conservation.
    bool can(Board const &b,int player,int goal){
        if(b[m]>=goal) return true;
        if(2*half-b[step+m]<goal) return false;
        int a=row(b,0);
        if(!a || !row(b,1)) return b[m]+a>=goal;
        // Cache by physical pit contents and side to move. Bounds are on A's
        // additional gains. Store the upper bound as the guaranteed gains of B.
        Board key=b;
        key[m]=player;key[step+m]=0;
        int target=goal-b[m], remaining=2*half-b[m]-b[step+m];
        size_t slot=H{}(key)&(cache.size()-1);
        auto &hit=cache[slot];
        if(hit.board==key){
            if(hit.lo>=target)return true;
            if(remaining-hit.negHi<target)return false;
        }
        struct Move{Board b;int who,order;};
        Move children[6];int count=0;
        for(int pit=m;pit>0;--pit)if(b[step*player+pit-1]){
            Board c=b;
            int next=pick(c,player,pit);
            int order=100*(next==player)+c[step*player+m];
            int j=count++;
            while(j && children[j-1].order<order){children[j]=children[j-1];--j;}
            children[j]={c,next,order};
        }
        bool result=player==1;
        for(int j=0;j<count;j++){
            bool child=can(children[j].b,children[j].who,goal);
            if(child==(player==0)){result=child;break;}
        }
        if(hit.board!=key)hit=Entry{key,0,0};
        if(result)hit.lo=max<int>(hit.lo,target);
        else hit.negHi=max<int>(hit.negHi,remaining-target+1);
        if(hit.lo+hit.negHi>remaining)throw logic_error("contradictory bounds");
        return result;
    }
    void firsts(int const *margins){
        cout<<m<<" "<<n<<"   margins"<<flush;
        for(int i=1;i<=m;i++){
            Board b=start;
            int p=pick(b,0,i),score=half+margins[i-1]/2;
            if(!can(b,p,score) || can(b,p,score+1))throw logic_error("wrong margin");
            cout<<" "<<margins[i-1]<<flush;
        }
        cout<<endl;
    }
    // Lower witnesses on the two largest boards. The matching upper
    // bound follows mathematically from Corollary 4 (B can get three).
    void witness(string const &line){
        Board b=start; int p=0;
        for(char c:line){
            if(p!=0 || !row(b,0) || !row(b,1))throw logic_error("early end");
            p=pick(b,0,c-'0');
        }
        if(p==0 && row(b,0))throw logic_error("unfinished turn");
        int score=2*half-3;
        if(!can(b,p,score))throw logic_error("failed lower bound");
        cout<<m<<" "<<n<<"  "<<line<<"  bank "<<int(b[m])
            <<"  A guarantees at least "<<score<<"  (upper bound by Corollary 4)"<<endl;
    }
    void verify(string const &line){
        Board b=start;int p=0;
        for(char c:line){
            if(p!=0 || !row(b,0) || !row(b,1))throw logic_error("premature ending");
            p=pick(b,0,c-'0');
        }
        if(p!=1 || !row(b,0) || !row(b,1))throw logic_error("expected live pass");
        bool lower=can(b,1,half), higher=can(b,1,half+1);
        if(!lower || higher)throw logic_error("unbalanced opening");
        cout<<m<<" "<<n<<"  "<<line<<"  bank "<<int(b[m])<<"  A guarantees "<<half
            <<" and cannot force "<<half+1<<"  draw "<<half<<"-"<<half<<endl;
    }
    unordered_set<Board,H> endings;
    uint64_t lines=0;
    void visit(Board const &b){
        for(int pit=1;pit<=m;++pit)if(b[pit-1]){
            Board c=b;
            int next=pick(c,0,pit);
            if(next==0 && row(c,0) && row(c,1))visit(c);
            else {++lines; endings.insert(c);}
        }
    }
    void standard(){
        visit(start);
        int at_least_half=0, wins=0, optimum=0, above=0, terminal=0, high=-1;
        int done=0;
        for(auto const &b:endings){
            if(++done%2000==0)cerr<<done<<endl;
            if(!row(b,0)){++terminal;high=max(high,int(b[m]));}
            at_least_half+=can(b,1,24);
            wins+=can(b,1,25);
        }
        cout<<"Sequences "<<lines<<", boards "<<endings.size()<<", terminal boards "<<terminal
            <<", largest terminal bank "<<high<<endl;
        cout<<"Wins "<<wins<<", draws "<<at_least_half-wins<<", losses "<<endings.size()-at_least_half<<endl;
        for(auto const &b:endings){
            if(can(b,1,45)){++optimum; above+=can(b,1,46);}
        }
        cout<<"A can force 45 on "<<optimum<<" boards, 46 on "<<above<<" boards."<<endl;
        if(lines!=26286 || endings.size()!=24347 || terminal!=41 || high!=41 || wins!=23832 ||
           at_least_half-wins!=106 || optimum!=172 || above!=0)throw logic_error("unexpected count");
    }
};
int main(int argc,char **argv){
    const string lines[3][6]={
        {"41","2","34312","142312","313121","22231241231"},
        {"13","12","2","33112433","153152411211","1223253521"},
        {"1","215","51236","21112462","3641411613","151323523161352"}
    };
    // Margins to check, transcribed from results/grid_p*.txt.
    const int margins[18][6]={
        {-2, +2, +2, +0},
        {-2, +0, +2, +0},
        {-6, -4, +20, -14},
        {+26, -12, -16, -20},
        {-30, -28, +36, +24},
        {+6, +44, -32, -36},
        {+2, +0, +2, +2, +2},
        {+2, -4, -4, +8, -4},
        {+8, +0, +6, +2, -6},
        {-32, -8, +30, -8, -26},
        {+44, -38, -44, -44, -44},
        {+56, +56, -44, +10, -44},
        {+0, +2, -2, +2, +2, +2},
        {-8, +0, +0, +2, +8, +6},
        {-16, -10, -12, -2, +14, +0},
        {+22, +38, +28, -26, +22, +42},
        {-50, -2, +54, -50, -50, -50},
        {+66, -64, -64, -64, -54, -64}
    };
    if(argc==2 && string(argv[1])=="witnesses"){
        Game(6,5,19).witness("3641424661665461");
        Game(6,6,19).witness("15251564434253321561345154266263656");
    } else if(argc==4 && string(argv[1])=="firsts"){
        int m=stoi(argv[2]),n=stoi(argv[3]);
        if(m<4||m>6||n<1||n>6)return 2;
        Game(m,n,m*n>=23?25:21).firsts(margins[(m-4)*6+n-1]);
    } else if(argc==2 && string(argv[1])=="draws"){
        for(int m=4;m<=6;++m)for(int k=1;k<=6;++k)
            Game(m,k,m*k>=28?23:20).verify(lines[m-4][k-1]);
    } else if(argc==2 && string(argv[1])=="standard")Game(6,4,26).standard();
    else {cerr<<"Usage: ./threshold draws | ./threshold witnesses | ./threshold standard | ./threshold firsts M N\n";return 2;}
}
