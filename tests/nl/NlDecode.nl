%{
#include <vector>
%}
%state {
    // mode 0: the action records the characters of the whole input, forward with get(), then backward with unget()
    // mode 1: the action reads the whole input with get(), then keeps 'cut' positions with less(cut)
    int mode = 0;
    unsigned int cut = 0;
    std::vector<std::pair<int, int>> forward;   // each character read, with the match length after it
    std::vector<int> backward;                  // the match length after each unget()
}
%%
.|\n        %name any   {
                            if (mode == 0)
                            {
                                unget();
                                for (int c = get(); c != eof; c = get())
                                    forward.emplace_back(c, getMatchLength());
                                while (getMatchLength() > 0)
                                {
                                    unget();
                                    backward.push_back(getMatchLength());
                                }
                                get();
                            }
                            else
                            {
                                while (get() != eof) {}
                                less(cut);
                            }
                            return getAcceptedLexeme();
                        }
%%
    void lessAfterReading(unsigned int cut) { current.mode = 1; current.cut = cut; }
    const std::vector<std::pair<int, int>>& forward() const { return current.forward; }
    const std::vector<int>& backward() const { return current.backward; }
