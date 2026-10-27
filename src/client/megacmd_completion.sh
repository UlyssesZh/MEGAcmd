
_megacmd()
{
	local cur opts
	COMPREPLY=()
	cur="${COMP_WORDS[COMP_CWORD]}"

	if [[ ${cur} == '=' ]]; then
		cur=""
	fi
	COMP_WORDS[0]="${COMP_WORDS[0]/mega-/}"
	linetoexec=""
	lasta=""
	for a in "${COMP_WORDS[@]}"; do
		if  [[ $a =~ ^.*([ \\]).*$ ]] && [[ $a != "\""* ]] && [[ $a != "'"* ]]; then
			lastcharina="${a: -1}"
			#add trailing space if ended in \ (it would have been strimmed)
			#and unescape symbols that dont need scaping between single quotes
			linetoexec=$linetoexec" '"$(echo $a | sed 's#\([^\\]\)\\$#\1\\ #g' | sed "s#\\\\\([ \<\>\|\`;:\"\!]\)#\1#g")"'"
		else
			if [[ ${a} == '=' ]] || [[ ${lasta} == '=' ]] || [[ ${a} == ':' ]] || [[ ${lasta} == ':' ]]; then
				linetoexec=$linetoexec$a
			else
				linetoexec=$linetoexec" "$a
				if [[ $a == "\""* ]] && [[ $a != *"\"" ]];then
					linetoexec=$linetoexec"\""
				fi
				if [[ $a == "'"* ]] && [[ $a != *"'" ]];then
					linetoexec=$linetoexec"'"
				fi
			fi
		fi
		lasta=$a
	done

	if [[ "$linetoexec" == *" " ]]
	then
		linetoexec="$linetoexec\"\""
	fi
	
	COMPREPLY=""
	opts="$(mega-exec completion --raw ${linetoexec/#mega-/} 2>/dev/null)"
	if [ $? -ne 0 ]; then
		COMPREPLY=""
		return $?
	fi

	# values come separated by 0x1F, and are names from the cloud: read them as data, never as code
	local aOPTS value closeandquote="'\\''"
	aOPTS=()
	IFS=$'\x1f' read -r -d '' -a aOPTS < <(printf '%s' "$opts")

	#escape what the shell would interpret once the value is in the command line
	COMPREPLY=()
	for value in "${aOPTS[@]}"; do
		if [[ $lasta == "\""* ]]; then
			value="${value//\\/\\\\}"
			value="${value//\$/\\\$}"
			value="${value//\`/\\\`}"
			value="${value//\"/\\\"}"
		elif [[ $lasta == "'"* ]]; then
			value="${value//\'/$closeandquote}"
		else
			printf -v value '%q' "$value"
			if [[ $value != "\$'"* ]]; then
				value="${value//:/\\:}"
			fi
		fi
		COMPREPLY+=("$value")
	done

	for i in "${COMPREPLY[@]}"; do
		if [[ ${i} == --*= ]] || [[ ${i} == */ ]]; then
			hash compopt 2>/dev/null >/dev/null && compopt -o nospace
		fi
	done

	if [[ $opts == "MEGACMD_USE_LOCAL_COMPLETION" ]]; then
		COMPREPLY=()
	fi

	if [[ $opts == "" ]]; then
		COMPREPLY=""
		compopt -o nospace
	fi

	return 0
}
for i in $(compgen -ca mega-); do
	IFS=" " complete -o default -F _megacmd $i
done
