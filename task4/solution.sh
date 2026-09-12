curl -L https://github.com/alexey-malov/os-course/archive/c825337c15c1ec06b1bc10620e9f3c3b0db12589.zip -o repo.zip
unzip repo.zip
rm -rf proj
mv os-course-c825337c15c1ec06b1bc10620e9f3c3b0db12589/labs/01/proj .
rm -rf os-course-* repo.zip

tar -czf proj.tar.gz proj

DIR="out"

if [ -d "$DIR" ]; then
    read -p "Каталог $DIR уже существует. Пересоздать его? (y/n): " answer

    if [[ "$answer" =~ ^[yY]$ ]]; then
        rm -rf "$DIR"
        mkdir "$DIR"
        echo "Каталог '$DIR' успешно пересоздан."
    else
        echo "Каталог не изменен."
    fi
else
    mkdir "$DIR"
    echo "Каталог $DIR успешно создан."
fi


cp proj.tar.gz out/
cd out

tar -xzf proj.tar.gz
rm proj.tar.gz

mkdir include src build

find proj \( -name "*.h" -o -name "*.hpp" \) -exec mv {} include/ \;

find proj -name "*.cpp" -exec mv {} src/ \;
rm -rf proj

g++ -Iinclude -Isrc src/lib.cpp src/main.cpp -o build/my_program

echo -e "30\n12" | ./build/my_program > stdout.txt