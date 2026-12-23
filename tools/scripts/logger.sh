ok=$(grep -R "@Ok" src/*.cpp | wc -l)
notok=$(grep -R "@NotOk" src/*.cpp | wc -l)
btodo=$(grep -R "@BIGTODO" src/*.cpp | wc -l)
mtodo=$(grep -R "@MEDIUMTODO" src/*.cpp | wc -l)
stodo=$(grep -R "@SMALLTODO" src/*.cpp | wc -l)

echo "@Ok $ok"
echo "@NotOk $notok"
echo "@BIGTODO $btodo"
echo "@MEDIUMTODO $mtodo"
echo "@SMALLTODO $stodo"
