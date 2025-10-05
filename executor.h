#ifndef EXECUTOR_H
#define EXECUTOR_H

#include <string>
#include "database.h"
#include "parser.h"

namespace databos {

class Executor {
private:
    Database& db;
    
    void printRow(const Row& row, const std::vector<Column>& columns, 
                  const std::vector<std::string>& selectCols);
    void printTable(const std::vector<Row>& rows, const std::vector<Column>& columns,
                   const std::vector<std::string>& selectCols);
    std::string dataTypeToString(DataType type);
    
public:
    Executor(Database& database);
    
    std::string execute(const ParsedCommand& cmd);
};

} 

#endif 
