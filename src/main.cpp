#include "interface.h"
#include <sqlite3.h>
#include <iostream>
#include <exceptions>

int main(){
    try
    {
        sqlite3* db;
        if(!sqlite3_open("database/suitcase.sql", &db)) throw DatabaseError("Error while opening the DB.\n");
    }
    catch(const std::exception& e)
    {
        std::cerr << e.what() << '\n';
    }
    
}