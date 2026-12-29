#include <iostream>
#include <sstream>
#include <algorithm>
#include <cstring>
int main()
{
    char str1[1024]{};
    std::memcpy(&str1, "Waiting...\n\0Start!\n\0", 21);
    std::cout << str1 << std::endl;
    auto it = std::find(std::begin(str1), std::end(str1), '\0');
    *it = ' ';
    std::stringstream ss(str1);
    std::string res, res2;

    ss >> res >> res2 >> res2;

    std::cout <<"res = "<< res << ", res2 = " << res2 << std::endl;
}